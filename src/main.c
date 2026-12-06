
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

/* Comandos enviados pela UART */

#define CMD_PLACA_A_TX 0xA1
#define CMD_PLACA_B_TX 0xA2

/* Identificação das placas */

#define PLACA_A 1
#define PLACA_B 2

/* Alterar para PLACA_A no firmware da primeira placa
 * e PLACA_B no firmware da segunda placa.
 */
#define IDENTIFICACAO_PLACA PLACA_B

/* UART utilizada */

#define UART_DEVICE_NODE DT_CHOSEN(zephyr_shell_uart)

/* =====================================
 * ESTADO DA PLACA
 * ===================================== */

#if IDENTIFICACAO_PLACA == PLACA_A

static volatile int modo_atual = MODO_TX;

#elif IDENTIFICACAO_PLACA == PLACA_B

static volatile int modo_atual = MODO_RX;

#else
#error "Identificacao de placa invalida"
#endif

/* =====================================
 * ATUALIZAÇÃO DOS LEDs
 * ===================================== */

static void atualizar_leds(void)
{
    if (modo_atual == MODO_TX) {

        gpio_pin_set_dt(&led_verde, 1);
        gpio_pin_set_dt(&led_azul, 0);

    }
    else {

        gpio_pin_set_dt(&led_verde, 0);
        gpio_pin_set_dt(&led_azul, 1);

    }
}

/* Work para atualizar os LEDs fora da interrupção UART */

#if IDENTIFICACAO_PLACA == PLACA_B

static void atualizar_leds_work_handler(struct k_work *work)
{
    ARG_UNUSED(work);

    atualizar_leds();
}

K_WORK_DEFINE(led_work, atualizar_leds_work_handler);

#endif

/* =====================================
 * GPIO - BOTÃO DA PLACA A
 * ===================================== */

#if IDENTIFICACAO_PLACA == PLACA_A

#define GPIOB_NODE DT_NODELABEL(gpiob)
#define PIN_BOTAO 0

static const struct device *gpio_b =
    DEVICE_DT_GET(GPIOB_NODE);

#endif

/* =====================================
 * UART
 * ===================================== */

/* Fila de transmissão */

NET_BUF_POOL_DEFINE(tx_pool, 8, 1, 0, NULL);

static K_FIFO_DEFINE(tx_queue);

static struct net_buf *tx_pending_buffer;

/* Dispositivo UART */

static const struct device *const uart_dev =
    DEVICE_DT_GET(UART_DEVICE_NODE);

/* =====================================
 * COLOCAR COMANDO NA FILA TX
 * ===================================== */

static void enviar_comando(uint8_t comando)
{
    struct net_buf *tx_buf;

    tx_buf = net_buf_alloc(&tx_pool, K_NO_WAIT);

    if (tx_buf == NULL) {
        return;
    }

    uint8_t *dados = net_buf_add(tx_buf, 1);

    dados[0] = comando;

    k_fifo_put(&tx_queue, tx_buf);

    uart_irq_tx_enable(uart_dev);
}

/* =====================================
 * INTERPRETAR COMANDO RECEBIDO
 * ===================================== */

#if IDENTIFICACAO_PLACA == PLACA_B

static void interpretar_comando(uint8_t comando)
{
    if (comando == CMD_PLACA_A_TX) {

        /* A transmite, B recebe */

        modo_atual = MODO_RX;

    }
    else if (comando == CMD_PLACA_B_TX) {

        /* B transmite, A recebe */

        modo_atual = MODO_TX;

    }
    else {

        /* Comando desconhecido */

        return;
    }

    /* Atualiza os LEDs fora da interrupção */

    k_work_submit(&led_work);
}

#endif

/* =====================================
 * CALLBACK DE INTERRUPÇÃO UART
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

#if IDENTIFICACAO_PLACA == PLACA_B

            interpretar_comando(c);

#endif

        }
    }

    /* ---------------------------------
     * TRANSMISSÃO
     * --------------------------------- */

    if (uart_irq_tx_ready(dev)) {

        /* Busca um novo buffer na fila */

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

        /* Envia os dados pela UART */

        int sent = uart_fifo_fill(
            dev,
            tx_pending_buffer->data,
            tx_pending_buffer->len
        );

        if (sent > 0) {

            net_buf_pull(tx_pending_buffer, sent);

        }

        /* Verifica se terminou o envio */

        if (tx_pending_buffer->len == 0) {

            net_buf_unref(tx_pending_buffer);

            tx_pending_buffer = NULL;

            /* Se a fila estiver vazia, desabilita TX */

            if (k_fifo_is_empty(&tx_queue)) {

                uart_irq_tx_disable(dev);

            }
        }
    }
}

/* =====================================
 * PROGRAMA PRINCIPAL
 * ===================================== */

int main(void)
{
    int rc;

    /* ---------------------------------
     * VERIFICAÇÃO DOS LEDs
     * --------------------------------- */

    if (!gpio_is_ready_dt(&led_azul) ||
        !gpio_is_ready_dt(&led_verde) ||
        !gpio_is_ready_dt(&led_vermelho)) {

        return 0;
    }

    /* Configura os LEDs como saídas */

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
     * VERIFICA UART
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
     * CONFIGURAÇÃO DO BOTÃO - PLACA A
     * --------------------------------- */

#if IDENTIFICACAO_PLACA == PLACA_A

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

#endif

    /* ---------------------------------
     * MOSTRA ESTADO INICIAL NOS LEDs
     * --------------------------------- */

    atualizar_leds();

    /* ---------------------------------
     * HABILITA RECEPÇÃO UART
     * --------------------------------- */

    uart_irq_tx_disable(uart_dev);

    uart_irq_rx_enable(uart_dev);

    /* =================================
     * LOOP DA PLACA A
     * ================================= */

#if IDENTIFICACAO_PLACA == PLACA_A

    int estado_anterior = gpio_pin_get(
        gpio_b,
        PIN_BOTAO
    );

    if (estado_anterior < 0) {
        return 0;
    }

    while (1) {

        int estado = gpio_pin_get(
            gpio_b,
            PIN_BOTAO
        );

        if (estado < 0) {
            k_msleep(10);
            continue;
        }

        /* Detecta pressionamento */

        if (estado_anterior == 1 && estado == 0) {

            /* Debounce */

            k_msleep(30);

            estado = gpio_pin_get(
                gpio_b,
                PIN_BOTAO
            );

            if (estado == 0) {

                /* Inverte o modo de operação */

                modo_atual = !modo_atual;

                /* Atualiza os LEDs da placa A */

                atualizar_leds();

                /* Envia o comando correspondente */

                if (modo_atual == MODO_TX) {

                    enviar_comando(CMD_PLACA_A_TX);

                }
                else {

                    enviar_comando(CMD_PLACA_B_TX);

                }

                /* Aguarda o botão ser solto */

                while (gpio_pin_get(gpio_b, PIN_BOTAO) == 0) {

                    k_msleep(10);

                }

                estado = 1;
            }
        }

        estado_anterior = estado;

        k_msleep(10);
    }

#else

    /* =================================
     * LOOP DA PLACA B
     * ================================= */

    while (1) {

        /* Aguarda comandos recebidos pela UART */

        k_sleep(K_FOREVER);

    }

#endif

    return 0;
}