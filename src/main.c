
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/net_buf.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <stdint.h>

/* =====================================
 * CONFIGURAÇÕES
 * ===================================== */

#define MODO_TX 0
#define MODO_RX 1

#define CMD_PLACA_A_TX 0xA1
#define CMD_PLACA_B_TX 0xA2

#define PLACA_A 1
#define PLACA_B 2

/* Alterar para PLACA_B ao compilar a segunda placa */
#define IDENTIFICACAO_PLACA PLACA_B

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

NET_BUF_POOL_DEFINE(tx_pool, 8, 1, 0, NULL);

static K_FIFO_DEFINE(tx_queue);

static struct net_buf *tx_pending_buffer;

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

        modo_atual = MODO_RX;

    }
    else if (comando == CMD_PLACA_B_TX) {

        modo_atual = MODO_TX;

    }
}

#endif

/* =====================================
 * CALLBACK DE INTERRUPÇÃO UART
 * ===================================== */

static void uart_isr_callback(const struct device *dev,
                              void *user_data)
{
    uint8_t c;

    if (!uart_irq_update(dev)) {
        return;
    }

    /* RECEPÇÃO */

    if (uart_irq_rx_ready(dev)) {

        while (uart_fifo_read(dev, &c, 1) == 1) {

#if IDENTIFICACAO_PLACA == PLACA_B

            interpretar_comando(c);

#endif

        }
    }

    /* TRANSMISSÃO */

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
 * PROGRAMA PRINCIPAL
 * ===================================== */

int main(void)
{
    int rc;

    /* VERIFICA UART */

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

#if IDENTIFICACAO_PLACA == PLACA_A

    /* CONFIGURAÇÃO DO BOTÃO */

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

    /* HABILITA RECEPÇÃO UART */

    uart_irq_tx_disable(uart_dev);
    uart_irq_rx_enable(uart_dev);

    /* =====================================
     * LOOP DA PLACA A
     * ===================================== */

#if IDENTIFICACAO_PLACA == PLACA_A

    int estado_anterior = gpio_pin_get(gpio_b, PIN_BOTAO);

    while (1) {

        int estado = gpio_pin_get(gpio_b, PIN_BOTAO);

        /* Detecta pressionamento */

        if (estado_anterior == 1 && estado == 0) {

            /* Debounce */

            k_msleep(30);

            estado = gpio_pin_get(gpio_b, PIN_BOTAO);

            if (estado == 0) {

                /* Inverte o estado */

                modo_atual = !modo_atual;

                /* Envia o estado atualizado */

                if (modo_atual == MODO_TX) {

                    enviar_comando(CMD_PLACA_A_TX);

                }
                else {

                    enviar_comando(CMD_PLACA_B_TX);

                }

                /* Aguarda soltar o botão */

                while (gpio_pin_get(gpio_b, PIN_BOTAO) == 0) {
                    k_msleep(10);
                }
            }
        }

        estado_anterior = estado;

        k_msleep(10);
    }

#else

    /* PLACA B: aguarda comandos UART */

    while (1) {
        k_sleep(K_FOREVER);
    }

#endif

    return 0;
}
