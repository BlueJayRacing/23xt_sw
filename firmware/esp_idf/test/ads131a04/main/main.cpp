#include <assert.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <stdio.h>
#include <cstdint>

//#include <test.hpp>
#include <ads131a04.hpp>

static const char* TAG = "main";

extern "C" void app_main(void) {
    spi_bus_config_t spi_cfg;
    memset(&spi_cfg, 0, sizeof(spi_bus_config_t));
    // spi_cfg.mosi_io_num = GPIO_NUM_18;
    // spi_cfg.miso_io_num = GPIO_NUM_20;
    // spi_cfg.sclk_io_num = GPIO_NUM_19;
    spi_cfg.quadwp_io_num = -1;
    spi_cfg.quadhd_io_num = -1;

    esp_err_t err = spi_bus_initialize(SPI2_HOST, &spi_cfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize SPI bus: %d\n", err);
        return;
    }
    else {
        ESP_LOGI(TAG, "SPI initialized");
    }

    ads131a04_init_param_t init_param = {
        // .cs_pin = GPIO_NUM_23,
        // .drdy_pin = GPIO_NUM_17,
        .spi_host = SPI2_HOST
    };

    int16_t data;
    ADS131A04 test;
    test.init(init_param);

    ads131a04_regs_t regs;
    memset(&regs, 0, sizeof(ads131a04_regs_t));

    // Default settings
    regs.vncp_enable = false;
    regs.internal_ref_enable = false;
    regs.hrm_enable = false;
    regs.wdt_enable = false;
    regs.crc_enable = false;
    regs.volt_ref = REFP_2442V;
    regs.comparator_thresh = COMP_TH_HIGH_95;
    regs.crc_mode = CRC_SENT_RECEIVE;
    regs.done_delay = DELAY_12NS;
    regs.hi_z_delay = DELAY_12NS;
    regs.word_size = WORDS_PER_FRAME_AUTO;
    regs.clk_source = XTAL1_CLKIN_PIN;
    regs.clkin_divider_ratio = CLKIN_DIVIDER_8;
    regs.iclk_divider_ratio = ICLK_DIVIDER_8;
    regs.oversampling_ratio = OVERSAMPLING_RATIO_400;
    regs.adc_enable = ALL_ADC_POWER_UP;
    regs.gain_1 = GAIN_1;
    regs.gain_2 = GAIN_1;
    regs.gain_3 = GAIN_1;
    regs.gain_4 = GAIN_1;


    esp_err_t ret = test.configure(regs);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure ADS131A04: %d", err);
    }
    else {
        ESP_LOGI(TAG, "Configure sucess");
    }
    
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(2500));
        test_ads1120.readADC(&data);
        ESP_LOGI(TAG, "%d", data);
    }
}