#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "display/lcd_display.h"
#include "application.h"
#include "button.h"
#include "config.h"

#include <esp_log.h>
#include <driver/gpio.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>

#define TAG "TDisplayS3Clone"

class TDisplayS3Clone : public WifiBoard {
private:
    Button boot_button_;
    LcdDisplay* display_ = nullptr;

    void InitializeDisplay() {
        //the panel is powered through a gpio, the backlight stays off until the first frame
        gpio_config_t out_conf = {};
        out_conf.mode = GPIO_MODE_OUTPUT;
        out_conf.pin_bit_mask = (1ULL << DISPLAY_POWER_GPIO) | (1ULL << DISPLAY_BACKLIGHT_GPIO) | (1ULL << DISPLAY_RD);
        ESP_ERROR_CHECK(gpio_config(&out_conf));
        gpio_set_level(DISPLAY_POWER_GPIO, 1);
        gpio_set_level(DISPLAY_BACKLIGHT_GPIO, 0);
        gpio_set_level(DISPLAY_RD, 1);

        esp_lcd_i80_bus_handle_t i80_bus = nullptr;
        esp_lcd_i80_bus_config_t bus_config = {};
        bus_config.dc_gpio_num = DISPLAY_DC;
        bus_config.wr_gpio_num = DISPLAY_WR;
        bus_config.clk_src = LCD_CLK_SRC_DEFAULT;
        bus_config.data_gpio_nums[0] = DISPLAY_D0;
        bus_config.data_gpio_nums[1] = DISPLAY_D1;
        bus_config.data_gpio_nums[2] = DISPLAY_D2;
        bus_config.data_gpio_nums[3] = DISPLAY_D3;
        bus_config.data_gpio_nums[4] = DISPLAY_D4;
        bus_config.data_gpio_nums[5] = DISPLAY_D5;
        bus_config.data_gpio_nums[6] = DISPLAY_D6;
        bus_config.data_gpio_nums[7] = DISPLAY_D7;
        bus_config.bus_width = 8;
        bus_config.max_transfer_bytes = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        bus_config.dma_burst_size = 64;
        ESP_ERROR_CHECK(esp_lcd_new_i80_bus(&bus_config, &i80_bus));

        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_io_i80_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS;
        io_config.pclk_hz = 20 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        io_config.dc_levels.dc_idle_level = 0;
        io_config.dc_levels.dc_cmd_level = 0;
        io_config.dc_levels.dc_dummy_level = 0;
        io_config.dc_levels.dc_data_level = 1;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_i80(i80_bus, &io_config, &panel_io));

        esp_lcd_panel_handle_t panel = nullptr;
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST;
        panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
        panel_config.bits_per_pixel = 16;
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));

        esp_lcd_panel_reset(panel);
        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_set_gap(panel, 0, 0);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);
        ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

        display_ = new SpiLcdDisplay(panel_io, panel,
                                     DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y,
                                     DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
        //first frame is ready, turn the backlight on
        gpio_set_level(DISPLAY_BACKLIGHT_GPIO, 1);
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
    }

public:
    TDisplayS3Clone() : boot_button_(BOOT_BUTTON_GPIO) {
        InitializeDisplay();
        InitializeButtons();
    }

    virtual AudioCodec* GetAudioCodec() override {
        static NoAudioCodecSimplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT,
            AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }
};

DECLARE_BOARD(TDisplayS3Clone);
