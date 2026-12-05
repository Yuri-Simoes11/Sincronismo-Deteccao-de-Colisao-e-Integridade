/*
 * EchoBot Hexadecimal - FRDM-KL25Z
 * Zephyr RTOS - Interrupt-Driven UART API
 *
 * Recebe bytes pela UART e devolve seus valores
 * em representação hexadecimal ASCII.
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/net_buf.h>
#include <zephyr/drivers/uart.h>
#include <string.h>

#define UART_DEVICE_NODE DT_CHOSEN(zephyr_shell_uart)

#define RX_CHUNK_LEN 32
#define MAX_TX_LEN   (RX_CHUNK_LEN * 3 + 2)

/* Pool de buffers para transmissão */
NET_BUF_POOL_DEFINE(tx_pool, 8, MAX_TX_LEN, 0, NULL);

/* Fila de transmissão */
static K_FIFO_DEFINE(tx_queue);

/* Buffer atualmente em transmissão */
static struct net_buf *tx_pending_buffer;

/* Buffer de recepção */
static uint8_t rx_buffer[RX_CHUNK_LEN];
static size_t rx_pos = 0;

/* Dispositivo UART */
static const struct device *const uart_dev =
    DEVICE_DT_GET(UART_DEVICE_NODE);


/*
 * Converte os dados recebidos para hexadecimal
 * e coloca o resultado na fila de transmissão.
 */
static void queue_rx_chunk(const struct device *dev)
{
    struct net_buf *tx_buf;

    if (rx_pos == 0) {
        return;
    }

    tx_buf = net_buf_alloc(&tx_pool, K_NO_WAIT);

    if (tx_buf == NULL) {
        rx_pos = 0;
        return;
    }

    memcpy(tx_buf->data, rx_buffer, rx_pos);

    net_buf_add(tx_buf, rx_pos);

    k_fifo_put(&tx_queue, tx_buf);

    rx_pos = 0;

    uart_irq_tx_enable(dev);
}

/*
 * Callback de interrupção UART
 */
static void uart_isr_callback(const struct device *dev,
                              void *user_data)
{
    uint8_t c;

    if (!uart_irq_update(dev)) {
        return;
    }

    /* =====================================
     * 1. RECEPÇÃO (RX)
     * ===================================== */

    if (uart_irq_rx_ready(dev)) {

        while (uart_fifo_read(dev, &c, 1) == 1) {

            rx_buffer[rx_pos++] = c;

            if (rx_pos >= RX_CHUNK_LEN) {
                queue_rx_chunk(dev);
            }
        }

        /* Envia também os bytes recebidos em blocos menores */
        queue_rx_chunk(dev);
    }


    /* =====================================
     * 2. TRANSMISSÃO (TX)
     * ===================================== */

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

        /* Envia os bytes pela FIFO UART */
        int sent = uart_fifo_fill(
            dev,
            tx_pending_buffer->data,
            tx_pending_buffer->len
        );

        if (sent > 0) {
            net_buf_pull(tx_pending_buffer, sent);
        }

        /* Verifica se terminou a transmissão */
        if (tx_pending_buffer->len == 0) {

            net_buf_unref(tx_pending_buffer);
            tx_pending_buffer = NULL;

            if (k_fifo_is_empty(&tx_queue)) {
                uart_irq_tx_disable(dev);
            }
        }
    }
}


/*
 * Programa principal
 */
int main(void)
{
    int rc;

    if (!device_is_ready(uart_dev)) {
        printk("Erro: UART nao esta pronta!\n");
        return 0;
    }

    rc = uart_irq_callback_user_data_set(
        uart_dev,
        uart_isr_callback,
        NULL
    );

    if (rc < 0) {
        printk("Erro ao registrar callback: %d\n", rc);
        return 0;
    }

    uart_irq_tx_disable(uart_dev);
    uart_irq_rx_enable(uart_dev);

    /* Aguarda indefinidamente pelas interrupções */
    while (1) {
        k_sleep(K_FOREVER);
    }

    return 0;
}
