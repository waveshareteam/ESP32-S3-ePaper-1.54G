#include "application.h"
#include "button.h"
#include "button_bsp.h"
#include "codecs/box_audio_codec.h"
#include "config.h"
#include "wifi_board.h"
#include <wifi_station.h>

#include "user_app.h"
#include "axp_prot.h"
#include <driver/i2c_master.h>
#include <esp_log.h>

#include "mcp_server.h"

#define TAG "waveshare-s3-ePaper-1.69-ER2"

class waveshare_s3_ePaper_1_69_ER2 : public WifiBoard {
  private:
    i2c_master_bus_handle_t codec_i2c_bus_;
    Button                  boot_button_;

    void InitializeCodecI2c() {
        ESP_ERROR_CHECK(i2c_master_get_bus_handle(0, &codec_i2c_bus_));
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto &app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting && !WifiStation::GetInstance().IsConnected()) {
                ResetWifiConfiguration();
            }
            app.ToggleChatState();
        });
    }

    void InitializeTools() {
        auto &mcp_server = McpServer::GetInstance();
        mcp_server.AddTool("self.disp.SwitchPictures", "刷新 SD 卡 img 文件夹中的图片，支持 JPG/JPEG、PNG、BMP，图片序号从1开始；指定图片时停止自动轮播", PropertyList({Property("value", kPropertyTypeInteger)}), [](const PropertyList &properties) -> ReturnValue {
            int value = properties["value"].value<int>();
            if (value < 1 || value > sdcard_bmp_Quantity) return false;
            return User_xiaozhi_select_image(value);
        });
        mcp_server.AddTool("self.disp.getNumberimages", "获取 SD 卡 img 文件夹中 JPG/JPEG、PNG、BMP 图片总数", PropertyList(), [](const PropertyList &) -> ReturnValue {
            return sdcard_bmp_Quantity;
        });
        mcp_server.AddTool("self.disp.imgloop", "开启整个 SD 卡 img 相册的自动轮播；默认每5分钟换一张，首次换图等待一个间隔", PropertyList(), [](const PropertyList &) -> ReturnValue {
            return User_xiaozhi_set_loop(true);
        });
        mcp_server.AddTool("self.disp.imgloopEit", "停止 SD 卡相册自动轮播，保留当前图片", PropertyList(), [](const PropertyList &) -> ReturnValue {
            return User_xiaozhi_set_loop(false);
        });
        mcp_server.AddTool("self.disp.imgsetTimerloop_min", "设置相册换图间隔，单位分钟，范围1到60，并开启整个 img 相册轮播", PropertyList({Property("timer", kPropertyTypeInteger, 1, 60)}), [](const PropertyList &properties) -> ReturnValue {
            return User_xiaozhi_set_interval((uint32_t)properties["timer"].value<int>() * 60U);
        });
        mcp_server.AddTool("self.disp.imgsetTimerloop_h", "设置相册换图间隔，单位小时，范围1到240，并开启整个 img 相册轮播", PropertyList({Property("timer", kPropertyTypeInteger, 1, 240)}), [](const PropertyList &properties) -> ReturnValue {
            return User_xiaozhi_set_interval((uint32_t)properties["timer"].value<int>() * 3600U);
        });
        mcp_server.AddTool("self.disp.isSLeep", "结束当前语音对话，进入待机状态", PropertyList(), [](const PropertyList &) -> ReturnValue {
            User_xiaozhi_stop_chat();
            return true;
        });
    }

  public:
    bool GetBatteryLevel(int &level, bool &charging, bool &discharging) override {
        axp_battery_status_t status;
        bool available = axp_get_battery_status(&status);
        level = status.level;
        charging = status.charging;
        discharging = status.discharging;
        return available;
    }

    waveshare_s3_ePaper_1_69_ER2()
        : boot_button_(button_boot_handle()) {
        InitializeCodecI2c();
        User_xiaozhi_app_init();
        InitializeButtons();
        InitializeTools();
    }

    virtual AudioCodec *GetAudioCodec() override {
        static BoxAudioCodec audio_codec(
            codec_i2c_bus_,
            AUDIO_INPUT_SAMPLE_RATE,
            AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_MCLK,
            AUDIO_I2S_GPIO_BCLK,
            AUDIO_I2S_GPIO_WS,
            AUDIO_I2S_GPIO_DOUT,
            AUDIO_I2S_GPIO_DIN,
            AUDIO_CODEC_PA_PIN,
            AUDIO_CODEC_ES8311_ADDR,
            AUDIO_CODEC_ES7210_ADDR,
            AUDIO_INPUT_REFERENCE);
        return &audio_codec;
    }


};

DECLARE_BOARD(waveshare_s3_ePaper_1_69_ER2);

/*
afe_config->agc_init = false;
*/
