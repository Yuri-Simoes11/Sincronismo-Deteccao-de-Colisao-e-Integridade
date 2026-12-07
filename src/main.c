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
#define LED_AZUL_NODE     DT_ALIAS(led0)
#define LED_VERDE_NODE    DT_ALIAS(led1)
#define LED_VERMELHO_NODE DT_ALIAS(led2)

static const struct gpio_dt_spec led_azul =
    GPIO_DT_SPEC_GET(LED_AZUL_NODE, gpios);

static const struct gpio_dt_spec led_verde =
    GPIO_DT_SPEC_GET(LED_VERDE_NODE, gpios);

static const struct gpio_dt_spec led_vermelho =
    GPIO_DT_SPEC_GET(LED_VERMELHO_NODE, gpios);

/* Modos de operação */
#define MODO_TX      0
#define MODO_RX      1
#define MODO_COLISAO 2

/* Comandos de solicitação */
#define CMD_PLACA_A_TX 0xA1
#define CMD_PLACA_B_TX 0xA2

/* Confirmações */
#define ACK_PLACA_A_TX 0xB1
#define ACK_PLACA_B_TX 0xB2

/* Sinal de colisão */
#define CMD_COLISAO 0xC0

/* Delimitador e limites de pacote de dados */
#define START_PACOTE 0x7E
#define MAX_PAYLOAD  32

/* Identificação das placas */
#define PLACA_A 1
#define PLACA_B 2

/* Alterar conforme a placa (PLACA_A ou PLACA_B) */
#define IDENTIFICACAO_PLACA PLACA_B

/* UART */
#define UART_DEVICE_NODE DT_CHOSEN(zephyr_shell_uart)

/* Temporizações */
#define TIMEOUT_ACK_MS           1000
#define INTERVALO_RECUPERACAO_MS 500
#define INTERVALO_BOTAO_MS       30
#define TEMPO_CLIQUE_LONGO_MS    500
#define TIMEOUT_PACOTE_RX_MS     200

/* =====================================
 * ESTADO DO PROTOCOLO
 * ===================================== */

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
 * ESTADO DE RECEPÇÃO DE PACOTE (INTEGRIDADE)
 * ===================================== */

typedef enum {
    RX_ESPERANDO_INICIO = 0,
    RX_LENDO_TAMANHO,
    RX_LENDO_PAYLOAD,
    RX_LENDO_CHECKSUM
} estado_rx_t;

static estado_rx_t estado_rx = RX_ESPERANDO_INICIO;
static uint8_t rx_len = 0;
static uint8_t rx_indice = 0;
static uint8_t rx_buffer[MAX_PAYLOAD];
static uint32_t ultimo_byte_rx = 0;

/* =====================================
 * GPIO - BOTÃO
 * ===================================== */

/* Ambas as placas utilizam PTB0 */
#define GPIOB_NODE DT_NODELABEL(gpiob)
#define PIN_BOTAO  0

static const struct device *gpio_b =
    DEVICE_DT_GET(GPIOB_NODE);

/* =====================================
 * UART
 * ===================================== */

static const struct device *const uart_dev =
    DEVICE_DT_GET(UART_DEVICE_NODE);

/* Pool de transmissão: 8 buffers de até 64 bytes */
NET_BUF_POOL_DEFINE(tx_pool, 8, 64, 0, NULL);

static K_FIFO_DEFINE(tx_queue);
static struct net_buf *tx_pending_buffer;

/* Fila de recepção */
K_MSGQ_DEFINE(rx_queue, sizeof(uint8_t), 64, 1);

/* =====================================
 * ATUALIZAÇÃO E SINALIZAÇÃO DOS LEDs
 * ===================================== */

static void atualizar_leds(void)
{
    if (colisao) {
        /* Colisão: LED vermelho */
        gpio_pin_set_dt(&led_azul, 0);
        gpio_pin_set_dt(&led_verde, 0);
        gpio_pin_set_dt(&led_vermelho, 1);
    } else if (modo_atual == MODO_TX) {
        /* Transmissão: LED verde */
        gpio_pin_set_dt(&led_azul, 0);
        gpio_pin_set_dt(&led_verde, 1);
        gpio_pin_set_dt(&led_vermelho, 0);
    } else {
        /* Recepção: LED azul */
        gpio_pin_set_dt(&led_azul, 1);
        gpio_pin_set_dt(&led_verde, 0);
        gpio_pin_set_dt(&led_vermelho, 0);
    }
}

/* Pisca o LED verde rapidamente para confirmar envio manual em MODO_TX */
static void sinalizar_envio_manual(void)
{
    gpio_pin_set_dt(&led_verde, 0);
    k_msleep(80);
    atualizar_leds();
}

/* Pisca o LED azul rapidamente para confirmar pacote íntegro em MODO_RX */
static void sinalizar_pacote_integro(void)
{
    gpio_pin_set_dt(&led_azul, 0);
    k_msleep(100);
    atualizar_leds();
}

/* Acende o LED vermelho brevemente para indicar falha de integridade */
static void sinalizar_erro_integridade(void)
{
    gpio_pin_set_dt(&led_azul, 0);
    gpio_pin_set_dt(&led_verde, 0);
    gpio_pin_set_dt(&led_vermelho, 1);
    k_msleep(250);
    atualizar_leds();
}

/* =====================================
 * CÁLCULO DE CHECKSUM (INTEGRIDADE)
 * ===================================== */

static uint8_t calcular_checksum(uint8_t len, const uint8_t *dados)
{
    uint8_t cs = len;

    for (uint8_t i = 0; i < len; i++) {
        cs ^= dados[i];
    }

    return cs;
}

/* =====================================
 * TRANSMISSÃO UART (COMANDOS E PACOTES)
 * ===================================== */

static int enviar_comando(uint8_t comando)
{
    struct net_buf *tx_buf = net_buf_alloc(&tx_pool, K_NO_WAIT);

    if (tx_buf == NULL) {
        return -1;
    }

    net_buf_add_u8(tx_buf, comando);
    k_fifo_put(&tx_queue, tx_buf);
    uart_irq_tx_enable(uart_dev);

    return 0;
}

static int enviar_pacote_dados(const uint8_t *dados, uint8_t len)
{
    if (modo_atual != MODO_TX || colisao || aguardando_ack) {
        return -1;
    }

    if (len == 0 || len > MAX_PAYLOAD) {
        return -1;
    }

    struct net_buf *tx_buf = net_buf_alloc(&tx_pool, K_NO_WAIT);

    if (tx_buf == NULL) {
        return -1;
    }

    uint8_t checksum = calcular_checksum(len, dados);

    /* Monta o frame: [0x7E] [LEN] [PAYLOAD...] [CHECKSUM] */
    net_buf_add_u8(tx_buf, START_PACOTE);
    net_buf_add_u8(tx_buf, len);
    net_buf_add_mem(tx_buf, dados, len);
    net_buf_add_u8(tx_buf, checksum);

    k_fifo_put(&tx_queue, tx_buf);
    uart_irq_tx_enable(uart_dev);

    return 0;
}

/* =====================================
 * CONTROLE DO RECEPTOR DE PACOTES
 * ===================================== */

static void resetar_receptor_pacote(void)
{
    estado_rx = RX_ESPERANDO_INICIO;
    rx_len = 0;
    rx_indice = 0;
}

static void verificar_timeout_pacote(void)
{
    if (estado_rx == RX_ESPERANDO_INICIO) {
        return;
    }

    uint32_t agora = k_uptime_get_32();

    if ((uint32_t)(agora - ultimo_byte_rx) >= TIMEOUT_PACOTE_RX_MS) {
        resetar_receptor_pacote();
        sinalizar_erro_integridade();
    }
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
    aguardando_ack = 0;
    resetar_receptor_pacote();

    atualizar_leds();
    enviar_comando(CMD_COLISAO);

#if IDENTIFICACAO_PLACA == PLACA_A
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

    modo_atual = modo_solicitado;
    aguardando_ack = 0;
    colisao = 0;

    atualizar_leds();
}

/* =====================================
 * PROCESSAR COMANDOS DE CONTROLE
 * ===================================== */

static void processar_comando(uint8_t comando)
{
    if (comando == CMD_COLISAO) {
        entrar_em_colisao();
        return;
    }

    if (comando == ACK_PLACA_A_TX ||
        comando == ACK_PLACA_B_TX) {
        processar_ack(comando);
        return;
    }

#if IDENTIFICACAO_PLACA == PLACA_A
    if (comando == CMD_PLACA_B_TX) {
        if (aguardando_ack) {
            entrar_em_colisao();
            return;
        }

        if (colisao) {
            return;
        }

        modo_atual = MODO_RX;
        resetar_receptor_pacote();
        atualizar_leds();
        enviar_comando(ACK_PLACA_B_TX);
    }
#endif

#if IDENTIFICACAO_PLACA == PLACA_B
    if (comando == CMD_PLACA_A_TX) {
        if (aguardando_ack) {
            entrar_em_colisao();
            return;
        }

        modo_atual = MODO_RX;
        colisao = 0;
        resetar_receptor_pacote();
        atualizar_leds();
        enviar_comando(ACK_PLACA_A_TX);
    }
#endif
}

/* =====================================
 * PROCESSAR BYTES RECEBIDOS (COMANDOS + PACOTES)
 * ===================================== */

static void processar_byte_rx(uint8_t byte)
{
    ultimo_byte_rx = k_uptime_get_32();

    if (estado_rx != RX_ESPERANDO_INICIO) {
        if (byte == CMD_COLISAO) {
            resetar_receptor_pacote();
            entrar_em_colisao();
            return;
        }

        switch (estado_rx) {
            case RX_LENDO_TAMANHO:
                if (byte == 0 || byte > MAX_PAYLOAD) {
                    resetar_receptor_pacote();
                    sinalizar_erro_integridade();
                } else {
                    rx_len = byte;
                    rx_indice = 0;
                    estado_rx = RX_LENDO_PAYLOAD;
                }
                break;

            case RX_LENDO_PAYLOAD:
                rx_buffer[rx_indice++] = byte;
                if (rx_indice >= rx_len) {
                    estado_rx = RX_LENDO_CHECKSUM;
                }
                break;

            case RX_LENDO_CHECKSUM: {
                uint8_t cs_calculado = calcular_checksum(rx_len, rx_buffer);

                resetar_receptor_pacote();

                if (byte == cs_calculado) {
                    sinalizar_pacote_integro();
                } else {
                    sinalizar_erro_integridade();
                }
                break;
            }

            default:
                resetar_receptor_pacote();
                break;
        }

        return;
    }

    if (byte == START_PACOTE) {
        if (modo_atual == MODO_RX && !colisao) {
            estado_rx = RX_LENDO_TAMANHO;
        }
        return;
    }

    processar_comando(byte);
}

/* =====================================
 * CALLBACK UART (ISR)
 * ===================================== */

static void uart_isr_callback(const struct device *dev,
                              void *user_data)
{
    uint8_t c;

    ARG_UNUSED(user_data);

    if (!uart_irq_update(dev)) {
        return;
    }

    /* RECEPÇÃO */
    if (uart_irq_rx_ready(dev)) {
        while (uart_fifo_read(dev, &c, 1) == 1) {
            k_msgq_put(&rx_queue, &c, K_NO_WAIT);
        }
    }

    /* TRANSMISSÃO */
    if (uart_irq_tx_ready(dev)) {
        if (tx_pending_buffer == NULL) {
            tx_pending_buffer = k_fifo_get(&tx_queue, K_NO_WAIT);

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
        iniciar_solicitacao(CMD_PLACA_B_TX, ACK_PLACA_B_TX, MODO_RX);
    } else {
        iniciar_solicitacao(CMD_PLACA_A_TX, ACK_PLACA_A_TX, MODO_TX);
    }
#elif IDENTIFICACAO_PLACA == PLACA_B
    if (modo_atual == MODO_RX) {
        iniciar_solicitacao(CMD_PLACA_B_TX, ACK_PLACA_B_TX, MODO_TX);
    } else {
        iniciar_solicitacao(CMD_PLACA_A_TX, ACK_PLACA_A_TX, MODO_RX);
    }
#endif
}

/* =====================================
 * AÇÃO MANUAL DO BOTÃO (ENVIO vs TROCA)
 * ===================================== */

static void tratar_acao_botao(uint32_t duracao_ms)
{
    if (colisao || aguardando_ack) {
        return;
    }

    /* Se estiver em MODO_TX e der um toque curto, envia 1 pacote manualmente */
    if (modo_atual == MODO_TX && duracao_ms < TEMPO_CLIQUE_LONGO_MS) {
        const uint8_t payload[] = "MSG_OK";

        if (enviar_pacote_dados(payload, sizeof(payload) - 1) == 0) {
            sinalizar_envio_manual();
        }
        return;
    }

    /* Toque longo em TX (ou qualquer toque em RX) solicita troca de modo */
    solicitar_alternancia();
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

    if ((uint32_t)(agora - instante_solicitacao) >= TIMEOUT_ACK_MS) {
        aguardando_ack = 0;

        if (colisao) {
#if IDENTIFICACAO_PLACA == PLACA_A
            proxima_recuperacao = agora + INTERVALO_RECUPERACAO_MS;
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
        iniciar_solicitacao(CMD_PLACA_A_TX, ACK_PLACA_A_TX, MODO_TX);
    }
}
#endif

/* =====================================
 * PROGRAMA PRINCIPAL
 * ===================================== */

int main(void)
{
    int rc;

    /* Verificar LEDs */
    if (!gpio_is_ready_dt(&led_azul) ||
        !gpio_is_ready_dt(&led_verde) ||
        !gpio_is_ready_dt(&led_vermelho)) {
        return 0;
    }

    if (gpio_pin_configure_dt(&led_azul, GPIO_OUTPUT_INACTIVE) < 0 ||
        gpio_pin_configure_dt(&led_verde, GPIO_OUTPUT_INACTIVE) < 0 ||
        gpio_pin_configure_dt(&led_vermelho, GPIO_OUTPUT_INACTIVE) < 0) {
        return 0;
    }

    /* Verificar GPIO do botão */
    if (!device_is_ready(gpio_b)) {
        return 0;
    }

    rc = gpio_pin_configure(gpio_b, PIN_BOTAO, GPIO_INPUT | GPIO_PULL_UP);
    if (rc < 0) {
        return 0;
    }

    /* Verificar UART */
    if (!device_is_ready(uart_dev)) {
        return 0;
    }

    rc = uart_irq_callback_user_data_set(uart_dev, uart_isr_callback, NULL);
    if (rc < 0) {
        return 0;
    }

    /* Estado inicial */
    atualizar_leds();

    uart_irq_tx_disable(uart_dev);
    uart_irq_rx_enable(uart_dev);

    int estado_anterior = gpio_pin_get(gpio_b, PIN_BOTAO);
    if (estado_anterior < 0) {
        return 0;
    }

    uint32_t instante_pressionado = 0;
    int botao_pressionado = 0;

    /* Loop principal */
    while (1) {
        uint8_t recebido;

        /* 1. Processar bytes recebidos (comandos e pacotes) */
        while (k_msgq_get(&rx_queue, &recebido, K_NO_WAIT) == 0) {
            processar_byte_rx(recebido);
        }

        /* 2. Verificar timeout de ACK e timeout de pacote incompleto */
        verificar_timeout();
        verificar_timeout_pacote();

        /* 3. Recuperação automática da colisão (Placa A) */
#if IDENTIFICACAO_PLACA == PLACA_A
        verificar_recuperacao();
#endif

        /* 4. Leitura manual do botão (toque curto vs toque longo) */
        int estado = gpio_pin_get(gpio_b, PIN_BOTAO);

        if (estado >= 0) {
            /* Borda de descida: botão acabou de ser apertado */
            if (estado_anterior == 1 && estado == 0) {
                k_msleep(INTERVALO_BOTAO_MS);
                estado = gpio_pin_get(gpio_b, PIN_BOTAO);

                if (estado == 0) {
                    botao_pressionado = 1;
                    instante_pressionado = k_uptime_get_32();
                }
            }
            /* Borda de subida: botão foi solto */
            else if (estado_anterior == 0 && estado == 1 && botao_pressionado) {
                uint32_t duracao = k_uptime_get_32() - instante_pressionado;
                botao_pressionado = 0;
                tratar_acao_botao(duracao);
            }

            estado_anterior = estado;
        }

        k_msleep(10);
    }

    return 0;
}