#include <driver/spi_slave.h>
#include <driver/spi_master.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include <freertos/FreeRTOS.h>
#include <stdio.h>
#include "ble_mesh_driver.hpp"

#define ROLE_PIN GPIO_NUM_4 //probably need to change later
#define HANDSHAKE_PIN GPIO_NUM_2
#define SPI_MOSI GPIO_NUM_11 //change all later 
#define SPI_MISO GPIO_NUM_13 //change all later
#define SPI_SCLK GPIO_NUM_12 //change all later
#define SPI_CS   GPIO_NUM_1 //change all later

#define SPI_SIZE 256

enum class BoardRole {
    RECEIVER,
    ADVERTISER
};

static BoardRole board_role;

static spi_device_handle_t spi_dev_;

static const char * TAG = "ble_mesh_driver";

BoardRole detect_board_role() {
    //return BoardRole::RECEIVER;
    return BoardRole::ADVERTISER;
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << ROLE_PIN),        // Select role GPIO
        .mode = GPIO_MODE_INPUT,                   // Read voltage from this pin
        .pull_up_en = GPIO_PULLUP_DISABLE,         // No internal pull-up
        .pull_down_en = GPIO_PULLDOWN_DISABLE,     // No internal pull-down
        .intr_type = GPIO_INTR_DISABLE             // No interrupts needed
    };

    ESP_ERROR_CHECK(gpio_config(&io_conf));

    int level = gpio_get_level(ROLE_PIN);

    if (level == 0) {
        ESP_LOGI(TAG, "Board role: BLE RECEIVER");
        return BoardRole::RECEIVER;
    } else {
        ESP_LOGI(TAG, "Board role: BLE ADVERTISER");
        return BoardRole::ADVERTISER;
    }
} 

void spi_send_loop(BLEMeshDriver& driver)
{   

    spi_device_interface_config_t master_cfg = {};

    master_cfg.clock_speed_hz = 100000; // 1 MHz
    master_cfg.mode = 2;
    master_cfg.flags = SPI_DEVICE_HALFDUPLEX;
    master_cfg.spics_io_num = SPI_CS;
    master_cfg.queue_size = 8;
    master_cfg.pre_cb = NULL;
    master_cfg.post_cb = NULL;
    

    spi_bus_config_t spi_cfg;
    memset(&spi_cfg, 0, sizeof(spi_bus_config_t));

    spi_cfg.mosi_io_num   = GPIO_NUM_18;
    spi_cfg.miso_io_num   = GPIO_NUM_20;
    spi_cfg.sclk_io_num   = GPIO_NUM_19;
    spi_cfg.quadwp_io_num = -1;
    spi_cfg.quadhd_io_num = -1;



    ESP_ERROR_CHECK(gpio_set_direction(HANDSHAKE_PIN, GPIO_MODE_INPUT));
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&spi_cfg,SPI_DMA_CH_AUTO));//might to need to change DMA channel

    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &master_cfg, &(spi_dev_)));
    
    ESP_ERROR_CHECK(driver.start_receiver());



    /*
    std::vector<uint8_t> buf = {
        0x00, 0x00, 0x00, 0x00,
        'T', 'h', 'i', 's', 'i', 's', ' ', 'a', 'n', ' ', 'e', 'x', 'a', 'm', 'p', 'l', 'e', ' ', 
        'p', 'a', 'y', 'l', 'o', 'a', 'd', ' ', 'l', 'e', 's', 's', ' ', 't', 'h', 'a', 'n', ' ', 
        '2', '4', '8', ' ', 'b', 'y', 't', 'e', 's',
    };*/
    
    uint8_t buf[SPI_SIZE];


    while (1) {

        size_t received_bytes = driver.receive_packet(buf, sizeof(buf));
        ESP_LOGI(TAG, "Network received packet: %lu", (unsigned long)buf_to_uint32(buf));
        ESP_LOG_BUFFER_HEX(TAG, buf, received_bytes);

        // Wait until slave says it is ready
        while (gpio_get_level(HANDSHAKE_PIN) == 0) {
            vTaskDelay(1);
        }

        spi_transaction_t t = {};
        //t.tx_buffer = buf.data();
        //t.length = buf.size() * 8;

        t.tx_buffer = buf;
        t.length = received_bytes * 8;

        ESP_LOGI(TAG, "SLAVE READY, SENDING");

        ESP_ERROR_CHECK(
            //spi_device_transmit(spi_dev_, &t);
            spi_device_polling_transmit(spi_dev_, &t)
        );

        ESP_LOGI(TAG, "TRANSACTION COMPLETE");

        // Do not send another transaction until
        // not sure if this should be high or low ????
        while (gpio_get_level(HANDSHAKE_PIN) == 1) {
            vTaskDelay(1);
        }

        ESP_LOGI(TAG, "SLAVE HANDSHAKE RESET");
    }
    


}

void spi_read_loop(BLEMeshDriver& driver)
{
    gpio_set_direction(HANDSHAKE_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(HANDSHAKE_PIN, 0);

    spi_slave_interface_config_t slave_config = {};

    // s3 pins
    spi_bus_config_t spi_cfg = {};

    spi_cfg.mosi_io_num   = GPIO_NUM_20;
    spi_cfg.miso_io_num   = GPIO_NUM_18;
    spi_cfg.sclk_io_num   = GPIO_NUM_19;
    slave_config.spics_io_num = SPI_CS;
    
    slave_config.flags         = 0;
    slave_config.queue_size    = 4;
    slave_config.mode          = 2;
    // slave_config.post_setup_cb = to_recv;
    // slave_config.post_trans_cb = sent;

    gpio_config_t handshake_cfg = {};
    handshake_cfg.pin_bit_mask  = (1ULL << HANDSHAKE_PIN);
    handshake_cfg.mode          = GPIO_MODE_OUTPUT;
    handshake_cfg.pull_up_en    = GPIO_PULLUP_DISABLE;
    handshake_cfg.pull_down_en  = GPIO_PULLDOWN_DISABLE;
    handshake_cfg.intr_type     = GPIO_INTR_DISABLE;
    gpio_config(&handshake_cfg);
    gpio_set_level(HANDSHAKE_PIN, 0);

    esp_err_t err = spi_slave_initialize(SPI2_HOST, &spi_cfg, &slave_config, SPI_DMA_CH_AUTO);
    switch (err) {
        case ESP_OK:
            ESP_LOGI(TAG, "Initialized spi slave interface");
            break;
        case ESP_ERR_INVALID_ARG:
            ESP_LOGE(TAG, "Configuration is invalid");
            break;
        case ESP_ERR_INVALID_STATE:
            ESP_LOGE(TAG, "Host is already in use");
            break;
        case ESP_ERR_NOT_FOUND:
            ESP_LOGE(TAG, "No available DMA channel");
            break;
        case ESP_ERR_NO_MEM:
            ESP_LOGE(TAG, "Out of memeory");
            break;
    }

    WORD_ALIGNED_ATTR uint8_t * sendbuf;
    WORD_ALIGNED_ATTR uint8_t * recvbuf;

    sendbuf = static_cast<uint8_t *>(spi_bus_dma_memory_alloc(SPI2_HOST, SPI_SIZE, 0));
    recvbuf = static_cast<uint8_t *>(spi_bus_dma_memory_alloc(SPI2_HOST, SPI_SIZE, 0));

    assert(sendbuf != nullptr);
    assert(recvbuf != nullptr);

    memset(sendbuf, 0, SPI_SIZE);
    memset(recvbuf, 0, SPI_SIZE);

#ifndef NO_TEENSY
    std::vector<uint8_t> payload;

    ESP_ERROR_CHECK(driver.start_advertising(true));

    while (1) {
        payload.clear();
        memset(sendbuf, 0, SPI_SIZE);
        memset(recvbuf, 0, SPI_SIZE);

        spi_slave_transaction_t wsg_trans = {};
        wsg_trans.length = SPI_SIZE << 3;
        wsg_trans.tx_buffer = sendbuf;
        wsg_trans.rx_buffer = recvbuf;

        ESP_ERROR_CHECK(spi_slave_queue_trans(SPI2_HOST, &wsg_trans, portMAX_DELAY));

        gpio_set_level(HANDSHAKE_PIN, 1);

        ESP_LOGI(TAG, "WAITING FOR TRANS RESULT");
        spi_slave_transaction_t* result;
        ESP_ERROR_CHECK(spi_slave_get_trans_result(SPI2_HOST, &result, portMAX_DELAY));
        ESP_LOGI(TAG, "GOT TRANS RESULT");

        //debugging   
        

        gpio_set_level(HANDSHAKE_PIN, 0);
        //uint8_t * data = (uint8_t *) result->rx_buffer;
        //int received_bytes = result->trans_len / 8;

        //ESP_LOGI(TAG, "got data with man id of %d %d, %d, %d", data[0], data[1], data[2], data[3]);
        //ESP_LOG_BUFFER_HEX(TAG, data, received_bytes);
        uint8_t* data = (uint8_t*) result->rx_buffer;
        int received_bytes = result->trans_len / 8;

        ESP_LOGI(TAG, "Received bits: %u", (unsigned)result->trans_len);
        ESP_LOGI(TAG, "Received bytes: %d", received_bytes);

        ESP_LOG_BUFFER_HEX(TAG, data, received_bytes);

        if (received_bytes >= 4) {

            ESP_LOGI(TAG, "Packet ID: %lu",
                    (unsigned long)buf_to_uint32(data));

            if (received_bytes > 4) {
                ESP_LOGI(TAG, "Received message: %.*s",
                        received_bytes - 4,
                        (char *)(data + 4));
            }
        }


        // Print text after the first 4 bytes
        if (received_bytes > 4) {
            ESP_LOGI(TAG, "Received message: %.*s",
                    received_bytes - 4,
                    (char *)(data + 4));}
        // std::vector<uint8_t> magic_buf(payload.end() - 4, payload.end());

        // uncomment later

         if (received_bytes >= 4 && received_bytes <= 231) {

            ESP_LOGI(TAG, "SPI received packet: %lu", (unsigned long)buf_to_uint32(data));

            payload.assign(data, data + received_bytes);

            esp_err_t ret = driver.set_adv_payload(payload);

            if (ret != ESP_OK) {
                ESP_LOGE(TAG, "Failed to set advertising payload");
            }
        }
        // if (true) {// validate_magic(magic_buf.data())) {
            
        //     payload.insert(payload.end(), data, data + SPI_SIZE);
        //     ESP_LOGW(TAG, "PAYLOAD SIZE %d", payload.size());

        //     esp_err_t ret = driver.stop_advertising();
        //     ESP_LOGI(TAG, "DID STOP %s", esp_err_to_name(ret));
        //     vTaskDelay(10);
        //     ret = driver.set_adv_payload(payload);
        //     vTaskDelay(10);
        //     driver.start_advertising(false);
        //     ESP_LOGI(TAG, "ERR %s", esp_err_to_name(ret));
        // } else {
        //     ESP_LOGE(TAG, "Invalid magic number, message not sent");
        // }
    }
        

#else
    uint32_t counter = 0;

    std::vector<uint8_t> payload = {
        0x00, 0x00, 0x00, 0x00,
        'T', 'h', 'i', 's', 'i', 's', ' ', 'a', 'n', ' ', 'e', 'x', 'a', 'm', 'p', 'l', 'e', ' ', 
        'p', 'a', 'y', 'l', 'o', 'a', 'd', ' ', 'l', 'e', 's', 's', ' ', 't', 'h', 'a', 'n', ' ', 
        '2', '4', '8', ' ', 'b', 'y', 't', 'e', 's',
    };

    while (1) {
        uint32_to_buf(counter, payload.data());

        esp_err_t ret = driver.set_adv_payload(payload);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to set advertising payload for cont. adv");
        }

        counter++;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
#endif
}


extern "C" void app_main()
{
    BoardRole board_role = detect_board_role();

    BLEMeshDriver mesh("mesh_board");

    if (board_role == BoardRole::RECEIVER) {

        ESP_LOGI(TAG, "Starting receiver / SPI master");

        spi_send_loop(mesh);

    } else {

        ESP_LOGI(TAG, "Starting advertiser / SPI slave");

        spi_read_loop(mesh);
    }
}