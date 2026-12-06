
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/net_buf.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <stdint.h>

/* =====================================
 * CONFIGURAÇÕES
 * ===================================== */

/* LEDs da FRDM-KL25Z */

#define LED_AZUL_NODE DT_ALIAS(led0)
#define LED_VERDE_NODE DT_ALIAS(led1)
#define LED_VERMELHO_NODE DT_ALIAS(led2)

static const struct gpio_dt_spec led_azul =
    GPIO_DT_SPEC_GET(LED_AZUL_NODE, gpios);

static const struct gpio_dt_spec led_verde =
    GPIO_DT_SPEC_GET(LED_VERDE_NODE, gpios);

static const struct gpio_dt_spec led_vermelho =
    GPIO_DT_SPEC_GET(LED_VERMELHO_NODE, gpios);

/* Modos de operação */

#define MODO_TX 0
#define MODO_RX 1
#define MODO_COLISAO 2

/* Comandos de solicitação */

#define CMD_PLACA_A_TX 0xA1
#define CMD_PLACA_B_TX 0xA2

/* Confirmações */

#define ACK_PLACA_A_TX 0xB1
#define ACK_PLACA_B_TX 0xB2

/* Sinal de colisão */

#define CMD_COLISAO 0xC0

/* Identificação das placas */

#define PLACA_A 1
#define PLACA_B 2

/* Alterar conforme a placa */

#define IDENTIFICACAO_PLACA PLACA_B

/* UART */

#define UART_DEVICE_NODE DT_CHOSEN(zephyr_shell_uart)

/* Temporizações */

#define TIMEOUT_ACK_MS 1000
#define INTERVALO_RECUPERACAO_MS 500
#define INTERVALO_BOTAO_MS 30

/* =====================================
 * ESTADO DO PROTOCOLO
 * ===================================== */

/* Estado de transmissão/recepção */

#if IDENTIFICACAO_PLACA == PLACA_A

static int modo_atual = MODO_TX;

#elif IDENTIFICACAO_PLACA == PLACA_B

static int modo_atual = MODO_RX;

#else
#error "Identificacao de placa invalida"
#endif

/* Estado de colisão */

static int colisao = 0;

/* Controle de solicitação pendente */

static int aguardando_ack = 0;

static uint8_t ack_esperado;

static int modo_solicitado;

static uint32_t instante_solicitacao;

/* Controle da recuperação */

static uint32_t proxima_recuperacao = 0;

/* =====================================
 * GPIO - BOTÃO
 * ===================================== */

/* Ambas as placas utilizam PTB0 */

#define GPIOB_NODE DT_NODELABEL(gpiob)
#define PIN_BOTAO 0

static const struct device *gpio_b =
    DEVICE_DT_GET(GPIOB_NODE);

/* =====================================
 * UART
 * ===================================== */

static const struct device *const uart_dev =
    DEVICE_DT_GET(UART_DEVICE_NODE);

/* Fila de transmissão */

NET_BUF_POOL_DEFINE(tx_pool, 8, 1, 0, NULL);

static K_FIFO_DEFINE(tx_queue);

static struct net_buf *tx_pending_buffer;

/* Fila de recepção */

K_MSGQ_DEFINE(rx_queue, sizeof(uint8_t), 32, 1);

/* =====================================
 * ATUALIZAÇÃO DOS LEDs
 * ===================================== */

static void atualizar_leds(void)
{
    if (colisao) {

        /* Colisão: LED vermelho */

        gpio_pin_set_dt(&led_azul, 0);
        gpio_pin_set_dt(&led_verde, 0);
        gpio_pin_set_dt(&led_vermelho, 1);

    }
    else if (modo_atual == MODO_TX) {

        /* Transmissão: LED verde */

        gpio_pin_set_dt(&led_azul, 0);
        gpio_pin_set_dt(&led_verde, 1);
        gpio_pin_set_dt(&led_vermelho, 0);

    }
    else {

        /* Recepção: LED azul */

        gpio_pin_set_dt(&led_azul, 1);
        gpio_pin_set_dt(&led_verde, 0);
        gpio_pin_set_dt(&led_vermelho, 0);

    }
}

/* =====================================
 * TRANSMISSÃO UART
 * ===================================== */

static int enviar_comando(uint8_t comando)
{
    struct net_buf *tx_buf;

    tx_buf = net_buf_alloc(&tx_pool, K_NO_WAIT);

    if (tx_buf == NULL) {
        return -1;
    }

    uint8_t *dados = net_buf_add(tx_buf, 1);

    dados[0] = comando;

    k_fifo_put(&tx_queue, tx_buf);

    uart_irq_tx_enable(uart_dev);

    return 0;
}

/* =====================================
 * INICIAR SOLICITAÇÃO
 * ===================================== */

static int iniciar_solicitacao(uint8_t comando,
                               uint8_t confirmacao,
                               int novo_modo)
{
    if (aguardando_ack) {
        return -1;
    }

    ack_esperado = confirmacao;

    modo_solicitado = novo_modo;

    aguardando_ack = 1;

    instante_solicitacao = k_uptime_get_32();

    int rc = enviar_comando(comando);

    if (rc < 0) {

        aguardando_ack = 0;

        return -1;
    }

    return 0;
}

/* =====================================
 * ENTRAR EM ESTADO DE COLISÃO
 * ===================================== */

static void entrar_em_colisao(void)
{
    if (colisao) {
        return;
    }

    colisao = 1;

    /* Cancela solicitação pendente */

    aguardando_ack = 0;

    /* Mostra colisão nos LEDs */

    atualizar_leds();

    /* Avisa a outra placa */

    enviar_comando(CMD_COLISAO);

#if IDENTIFICACAO_PLACA == PLACA_A

    /* A terá prioridade na recuperação */

    proxima_recuperacao =
        k_uptime_get_32() + INTERVALO_RECUPERACAO_MS;

#endif
}

/* =====================================
 * PROCESSAR ACK
 * ===================================== */

static void processar_ack(uint8_t comando)
{
    if (!aguardando_ack) {
        return;
    }

    if (comando != ack_esperado) {
        return;
    }

    /* Confirma o novo estado */

    modo_atual = modo_solicitado;

    aguardando_ack = 0;

    /* Sai da colisão, se estiver recuperando */

    colisao = 0;

    atualizar_leds();
}

/* =====================================
 * PROCESSAR COMANDOS RECEBIDOS
 * ===================================== */

static void processar_comando(uint8_t comando)
{
    /* ---------------------------------
     * COLISÃO
     * --------------------------------- */

    if (comando == CMD_COLISAO) {

        entrar_em_colisao();

        return;
    }

    /* ---------------------------------
     * ACK
     * --------------------------------- */

    if (comando == ACK_PLACA_A_TX ||
        comando == ACK_PLACA_B_TX) {

        processar_ack(comando);

        return;
    }

    /* ---------------------------------
     * PLACA A
     * --------------------------------- */

#if IDENTIFICACAO_PLACA == PLACA_A

    if (comando == CMD_PLACA_B_TX) {

        /* Se A também estiver solicitando,
         * houve disputa de transmissão.
         */

        if (aguardando_ack) {

            entrar_em_colisao();

            return;
        }

        /* Durante colisão, A aguarda
         * a recuperação prioritária.
         */

        if (colisao) {
            return;
        }

        /* B assumirá TX, A passa para RX */

        modo_atual = MODO_RX;

        atualizar_leds();

        enviar_comando(ACK_PLACA_B_TX);
    }

#endif

    /* ---------------------------------
     * PLACA B
     * --------------------------------- */

#if IDENTIFICACAO_PLACA == PLACA_B

    if (comando == CMD_PLACA_A_TX) {

        /* Se B também estiver solicitando,
         * houve disputa de transmissão.
         */

        if (aguardando_ack) {

            entrar_em_colisao();

            return;
        }

        /* B aceita a recuperação de A,
         * mesmo estando em colisão.
         */

        modo_atual = MODO_RX;

        colisao = 0;

        atualizar_leds();

        enviar_comando(ACK_PLACA_A_TX);
    }

#endif
}

/* =====================================
 * CALLBACK UART
 * ===================================== */

static void uart_isr_callback(const struct device *dev,
                              void *user_data)
{
    uint8_t c;

    ARG_UNUSED(user_data);

    if (!uart_irq_update(dev)) {
        return;
    }

    /* ---------------------------------
     * RECEPÇÃO
     * --------------------------------- */

    if (uart_irq_rx_ready(dev)) {

        while (uart_fifo_read(dev, &c, 1) == 1) {

            /* A interpretação será feita
             * na thread principal.
             */

            k_msgq_put(&rx_queue, &c, K_NO_WAIT);
        }
    }

    /* ---------------------------------
     * TRANSMISSÃO
     * --------------------------------- */

    if (uart_irq_tx_ready(dev)) {

        if (tx_pending_buffer == NULL) {

            tx_pending_buffer = k_fifo_get(
                &tx_queue,
                K_NO_WAIT
            );

            if (tx_pending_buffer == NULL) {

                uart_irq_tx_disable(dev);

                return;
            }
        }

        int sent = uart_fifo_fill(
            dev,
            tx_pending_buffer->data,
            tx_pending_buffer->len
        );

        if (sent > 0) {

            net_buf_pull(tx_pending_buffer, sent);
        }

        if (tx_pending_buffer->len == 0) {

            net_buf_unref(tx_pending_buffer);

            tx_pending_buffer = NULL;

            if (k_fifo_is_empty(&tx_queue)) {

                uart_irq_tx_disable(dev);
            }
        }
    }
}

/* =====================================
 * SOLICITAR ALTERNÂNCIA PELO BOTÃO
 * ===================================== */

static void solicitar_alternancia(void)
{
    if (colisao || aguardando_ack) {
        return;
    }

#if IDENTIFICACAO_PLACA == PLACA_A

    if (modo_atual == MODO_TX) {

        /* A deixa TX e solicita B como TX */

        iniciar_solicitacao(
            CMD_PLACA_B_TX,
            ACK_PLACA_B_TX,
            MODO_RX
        );

    }
    else {

        /* A solicita novamente TX */

        iniciar_solicitacao(
            CMD_PLACA_A_TX,
            ACK_PLACA_A_TX,
            MODO_TX
        );
    }

#elif IDENTIFICACAO_PLACA == PLACA_B

    if (modo_atual == MODO_RX) {

        /* B solicita TX */

        iniciar_solicitacao(
            CMD_PLACA_B_TX,
            ACK_PLACA_B_TX,
            MODO_TX
        );

    }
    else {

        /* B solicita que A assuma TX */

        iniciar_solicitacao(
            CMD_PLACA_A_TX,
            ACK_PLACA_A_TX,
            MODO_RX
        );
    }

#endif
}

/* =====================================
 * CONTROLE DE TIMEOUT
 * ===================================== */

static void verificar_timeout(void)
{
    if (!aguardando_ack) {
        return;
    }

    uint32_t agora = k_uptime_get_32();

    if ((uint32_t)(agora - instante_solicitacao)
        >= TIMEOUT_ACK_MS) {

        aguardando_ack = 0;

        /* Em operação normal, mantém o
         * estado anterior.
         */

        if (colisao) {

#if IDENTIFICACAO_PLACA == PLACA_A

            /* Agenda nova tentativa de recuperação */

            proxima_recuperacao =
                agora + INTERVALO_RECUPERACAO_MS;

#endif
        }
    }
}

/* =====================================
 * RECUPERAÇÃO AUTOMÁTICA
 * ===================================== */

#if IDENTIFICACAO_PLACA == PLACA_A

static void verificar_recuperacao(void)
{
    if (!colisao || aguardando_ack) {
        return;
    }

    uint32_t agora = k_uptime_get_32();

    if ((int32_t)(agora - proxima_recuperacao) >= 0) {

        /* A tem prioridade para recuperar */

        iniciar_solicitacao(
            CMD_PLACA_A_TX,
            ACK_PLACA_A_TX,
            MODO_TX
        );

        /* Se não receber ACK, haverá nova tentativa
         * após o timeout.
         */
    }
}

#endif

/* =====================================
 * PROGRAMA PRINCIPAL
 * ===================================== */

int main(void)
{
    int rc;

    /* ---------------------------------
     * VERIFICAR LEDs
     * --------------------------------- */

    if (!gpio_is_ready_dt(&led_azul) ||
        !gpio_is_ready_dt(&led_verde) ||
        !gpio_is_ready_dt(&led_vermelho)) {

        return 0;
    }

    rc = gpio_pin_configure_dt(
        &led_azul,
        GPIO_OUTPUT_INACTIVE
    );

    if (rc < 0) {
        return 0;
    }

    rc = gpio_pin_configure_dt(
        &led_verde,
        GPIO_OUTPUT_INACTIVE
    );

    if (rc < 0) {
        return 0;
    }

    rc = gpio_pin_configure_dt(
        &led_vermelho,
        GPIO_OUTPUT_INACTIVE
    );

    if (rc < 0) {
        return 0;
    }

    /* ---------------------------------
     * VERIFICAR GPIO DO BOTÃO
     * --------------------------------- */

    if (!device_is_ready(gpio_b)) {
        return 0;
    }

    rc = gpio_pin_configure(
        gpio_b,
        PIN_BOTAO,
        GPIO_INPUT | GPIO_PULL_UP
    );

    if (rc < 0) {
        return 0;
    }

    /* ---------------------------------
     * VERIFICAR UART
     * --------------------------------- */

    if (!device_is_ready(uart_dev)) {
        return 0;
    }

    rc = uart_irq_callback_user_data_set(
        uart_dev,
        uart_isr_callback,
        NULL
    );

    if (rc < 0) {
        return 0;
    }

    /* ---------------------------------
     * ESTADO INICIAL
     * --------------------------------- */

    atualizar_leds();

    /* ---------------------------------
     * HABILITAR RECEPÇÃO UART
     * --------------------------------- */

    uart_irq_tx_disable(uart_dev);

    uart_irq_rx_enable(uart_dev);

    /* ---------------------------------
     * ESTADO INICIAL DO BOTÃO
     * --------------------------------- */

    int estado_anterior = gpio_pin_get(
        gpio_b,
        PIN_BOTAO
    );

    if (estado_anterior < 0) {
        return 0;
    }

    /* =================================
     * LOOP PRINCIPAL
     * ================================= */

    while (1) {

        uint8_t recebido;

        /* ---------------------------------
         * PROCESSAR BYTES RECEBIDOS
         * --------------------------------- */

        while (k_msgq_get(
            &rx_queue,
            &recebido,
            K_NO_WAIT
        ) == 0) {

            processar_comando(recebido);
        }

        /* ---------------------------------
         * VERIFICAR TIMEOUT
         * --------------------------------- */

        verificar_timeout();

        /* ---------------------------------
         * RECUPERAÇÃO DA COLISÃO
         * --------------------------------- */

#if IDENTIFICACAO_PLACA == PLACA_A

        verificar_recuperacao();

#endif

        /* ---------------------------------
         * LEITURA DO BOTÃO
         * --------------------------------- */

        int estado = gpio_pin_get(
            gpio_b,
            PIN_BOTAO
        );

        if (estado >= 0) {

            /* Detecta borda de pressionamento */

            if (estado_anterior == 1 && estado == 0) {

                k_msleep(INTERVALO_BOTAO_MS);

                estado = gpio_pin_get(
                    gpio_b,
                    PIN_BOTAO
                );

                if (estado == 0) {

                    solicitar_alternancia();

                }
            }

            estado_anterior = estado;
        }

        k_msleep(10);
    }

    return 0;
}
