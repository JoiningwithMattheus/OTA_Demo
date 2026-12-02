#include "ota_network.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/sync.h"
#include "hardware/flash.h"

#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "lwip/apps/http_client.h"
#include "lwip/altcp.h"
#include "lwip/pbuf.h"

#include "ota_config.h"
#include "ota_flash.h"
#include "ota_flash_layout.h"

#define OTA_RX_BUFFER_SIZE 32768u

typedef struct
{
    uint8_t buffer[OTA_RX_BUFFER_SIZE];

    volatile uint32_t read_index;
    volatile uint32_t write_index;

    volatile uint32_t ack_pending;

    volatile bool http_done;
    volatile httpc_result_t http_result;
    volatile uint32_t server_status;
    volatile err_t http_error;

    volatile uint32_t expected_size;
    struct altcp_pcb *rx_pcb;
} ota_download_state_t;

static ota_download_state_t state;

static uint32_t ring_used(void)
{
    uint32_t write = state.write_index;
    uint32_t read = state.read_index;

    if (write >= read)
    {
        return write - read;
    }

    return OTA_RX_BUFFER_SIZE - read + write;
}

static uint32_t ring_free(void)
{
    return OTA_RX_BUFFER_SIZE - 1u - ring_used();
}

static void ring_copy_from_pbuf(
    struct pbuf *p,
    uint32_t length)
{
    uint32_t write = state.write_index;

    uint32_t first =
        OTA_RX_BUFFER_SIZE - write;

    if (first > length)
    {
        first = length;
    }

    pbuf_copy_partial(
        p,
        &state.buffer[write],
        first,
        0);

    if (first < length)
    {
        pbuf_copy_partial(
            p,
            &state.buffer[0],
            length - first,
            first);
    }

    state.write_index =
        (write + length) % OTA_RX_BUFFER_SIZE;
}

static uint32_t ring_copy_to_buffer(
    uint8_t *destination,
    uint32_t length)
{
    uint32_t used = ring_used();

    if (length > used)
    {
        length = used;
    }

    uint32_t read = state.read_index;

    uint32_t first =
        OTA_RX_BUFFER_SIZE - read;

    if (first > length)
    {
        first = length;
    }

    memcpy(
        destination,
        &state.buffer[read],
        first);

    if (first < length)
    {
        memcpy(
            destination + first,
            &state.buffer[0],
            length - first);
    }

    state.read_index =
        (read + length) % OTA_RX_BUFFER_SIZE;

    return length;
}

static uint32_t take_ack_count(uint32_t requested)
{
    uint32_t irq_state =
        save_and_disable_interrupts();

    uint32_t result = state.ack_pending;

    if (result > requested)
    {
        result = requested;
    }

    state.ack_pending -= result;

    restore_interrupts(irq_state);

    return result;
}

static int parse_http_status(const char *header)
{
    const char *space = strchr(header, ' ');

    if (!space)
    {
        return 0;
    }

    return atoi(space + 1);
}

static err_t ota_http_headers(
    httpc_state_t *connection,
    void *arg,
    struct pbuf *hdr,
    u16_t hdr_len,
    u32_t content_len)
{
    (void)connection;

    ota_download_state_t *s =
        (ota_download_state_t *)arg;

    char header_text[256];

    uint16_t copy_len = hdr_len;

    if (copy_len >= sizeof(header_text))
    {
        copy_len = sizeof(header_text) - 1u;
    }

    pbuf_copy_partial(
        hdr,
        header_text,
        copy_len,
        0);

    header_text[copy_len] = '\0';

    int status = parse_http_status(header_text);

    printf("[OTA] HTTP status: %d\n", status);

    if (status != 200)
    {
        printf("[OTA] Server did not return 200\n");
        return ERR_ABRT;
    }

    if (content_len == 0xffffffffu)
    {
        printf("[OTA] Missing Content-Length\n");
        return ERR_ABRT;
    }

    if (content_len == 0 ||
        content_len > OTA_SLOT_SIZE)
    {
        printf("[OTA] Invalid firmware size: %lu\n",
               (unsigned long)content_len);
        return ERR_ABRT;
    }

    s->expected_size = content_len;

    printf("[OTA] Firmware size: %lu bytes\n",
           (unsigned long)content_len);

    return ERR_OK;
}

static err_t ota_http_recv(
    void *arg,
    struct altcp_pcb *pcb,
    struct pbuf *p,
    err_t err)
{
    ota_download_state_t *s =
        (ota_download_state_t *)arg;

    if (!p)
    {
        return ERR_OK;
    }

    uint32_t length = p->tot_len;

    if (length > ring_free())
    {
        printf("[OTA] RX buffer overflow\n");

        pbuf_free(p);

        return ERR_ABRT;
    }

    s->rx_pcb = pcb;

    ring_copy_from_pbuf(
        p,
        length);

    s->ack_pending += length;

    pbuf_free(p);

    (void)err;

    return ERR_OK;
}

static void ota_http_result(
    void *arg,
    httpc_result_t result,
    u32_t rx_content_len,
    u32_t srv_res,
    err_t err)
{
    ota_download_state_t *s =
        (ota_download_state_t *)arg;

    s->http_result = result;
    s->server_status = srv_res;
    s->http_error = err;
    s->http_done = true;

    printf(
        "[OTA] HTTP finished: result=%d status=%lu received=%lu\n",
        result,
        (unsigned long)srv_res,
        (unsigned long)rx_content_len);
}

static bool validate_downloaded_image(
    ota_slot_t slot,
    uint32_t image_size)
{
    uint32_t base;

    if (slot == OTA_SLOT_A)
    {
        base = OTA_SLOT_A_ADDR;
    }
    else if (slot == OTA_SLOT_B)
    {
        base = OTA_SLOT_B_ADDR;
    }
    else
    {
        return false;
    }

    if (image_size < 8u ||
        image_size > OTA_SLOT_SIZE)
    {
        return false;
    }

    const uint32_t *vectors =
        (const uint32_t *)base;

    uint32_t initial_sp = vectors[0];
    uint32_t reset_handler =
        vectors[1] & ~1u;

    if (initial_sp < 0x20000000u ||
        initial_sp > 0x20042000u)
    {
        return false;
    }

    if (reset_handler < base ||
        reset_handler >= base + image_size)
    {
        return false;
    }

    return true;
}

bool ota_network_download_to_slot(
    ota_slot_t target_slot,
    uint32_t *image_size)
{
    if (!image_size)
    {
        return false;
    }

    memset(&state, 0, sizeof(state));

    printf(
        "[OTA] Preparing Slot %s\n",
        target_slot == OTA_SLOT_A ? "A" : "B");

    printf("[OTA] Erasing inactive slot...\n");

    if (!ota_flash_erase_slot(target_slot))
    {
        printf("[OTA] Flash erase failed\n");
        return false;
    }

    printf("[OTA] Slot erase complete\n");

    httpc_connection_t settings;

    memset(&settings, 0, sizeof(settings));

    settings.use_proxy = 0;
    settings.result_fn = ota_http_result;
    settings.headers_done_fn = ota_http_headers;

    printf(
        "[OTA] Downloading http://%s:%d%s\n",
        OTA_SERVER_HOST,
        OTA_SERVER_PORT,
        OTA_FIRMWARE_URI);

    cyw43_arch_lwip_begin();

    err_t err = httpc_get_file_dns(
        OTA_SERVER_HOST,
        OTA_SERVER_PORT,
        OTA_FIRMWARE_URI,
        &settings,
        ota_http_recv,
        &state,
        NULL);

    cyw43_arch_lwip_end();

    if (err != ERR_OK)
    {
        printf(
            "[OTA] HTTP start failed: %d\n",
            err);
        return false;
    }

    uint8_t page[FLASH_PAGE_SIZE];

    uint32_t page_length = 0;
    uint32_t page_source_bytes = 0;
    uint32_t flash_offset = 0;
    uint32_t downloaded = 0;

    while (true)
    {
        if (ring_used() > 0)
        {
            uint32_t needed =
                FLASH_PAGE_SIZE - page_length;

            uint32_t available =
                ring_used();

            uint32_t remaining =
                state.expected_size - downloaded;

            if (available > remaining)
            {
                available = remaining;
            }

            uint32_t take = available;

            if (take > needed)
            {
                take = needed;
            }

            if (take > 0)
            {
                uint32_t copied =
                    ring_copy_to_buffer(
                        page + page_length,
                        take);

                page_length += copied;
                page_source_bytes += copied;
                downloaded += copied;
            }
        }

        bool should_write_page =
            (page_length == FLASH_PAGE_SIZE);

        bool final_partial_page =
            state.http_done &&
            page_length > 0 &&
            ring_used() == 0;

        if (should_write_page || final_partial_page)
        {
            if (page_length < FLASH_PAGE_SIZE)
            {
                memset(
                    page + page_length,
                    0xFF,
                    FLASH_PAGE_SIZE - page_length);
            }

            if (!ota_flash_write_page(
                    target_slot,
                    flash_offset,
                    page))
            {
                printf(
                    "[OTA] Flash write failed at offset 0x%08lx\n",
                    (unsigned long)flash_offset);

                return false;
            }

            uint32_t ack =
                take_ack_count(page_source_bytes);

            if (ack > 0 && state.rx_pcb)
            {
                cyw43_arch_lwip_begin();

                altcp_recved(
                    state.rx_pcb,
                    (u16_t)ack);

                cyw43_arch_lwip_end();
            }

            flash_offset += FLASH_PAGE_SIZE;

            page_length = 0;
            page_source_bytes = 0;

            if (downloaded != 0 &&
                (downloaded % (16u * 1024u)) < FLASH_PAGE_SIZE)
            {
                printf(
                    "[OTA] Downloaded %lu / %lu bytes\n",
                    (unsigned long)downloaded,
                    (unsigned long)state.expected_size);
            }
        }

        if (state.http_done &&
            ring_used() == 0 &&
            page_length == 0)
        {
            break;
        }

        sleep_ms(2);
    }

    if (state.http_result != HTTPC_RESULT_OK ||
        state.server_status != 200)
    {
        printf("[OTA] HTTP transfer failed\n");
        return false;
    }

    if (downloaded != state.expected_size)
    {
        printf(
            "[OTA] Size mismatch: got %lu expected %lu\n",
            (unsigned long)downloaded,
            (unsigned long)state.expected_size);

        return false;
    }

    if (!validate_downloaded_image(
            target_slot,
            downloaded))
    {
        printf("[OTA] Image validation FAILED\n");
        return false;
    }

    printf("[OTA] Image validation PASS\n");

    *image_size = downloaded;

    return true;
}