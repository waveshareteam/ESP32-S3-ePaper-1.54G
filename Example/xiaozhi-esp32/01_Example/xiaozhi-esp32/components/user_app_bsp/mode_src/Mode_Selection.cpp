#include "user_app.h"
#include "axp_prot.h"
#include "user_audio_bsp.h"
#include "mode_selection_state.h"
#include "button_bsp.h"
#include "esp_log.h"
#include "nvs.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <algorithm>

static const char *TAG = "mode_selection";
static user_audio_bsp *dev_audio;
static TaskHandle_t audio_task;
static SemaphoreHandle_t audio_stopped;
static constexpr uint32_t AUDIO_STOP = UINT32_MAX;

static void request_prompt(uint32_t value) {
    // One latest command: obsolete prompts never queue behind a long clip.
    xTaskNotify(audio_task, value, eSetValueWithOverwrite);
}

static void audio_user_Task(void*) {
    uint32_t command = 0;
    bool pending = false;
    for (;;) {
        if (!pending) xTaskNotifyWait(0, UINT32_MAX, &command, portMAX_DELAY);
        pending = false;
        if (command == AUDIO_STOP) {
            dev_audio->Close_Play();
            xSemaphoreGive(audio_stopped);
            continue;
        }
        if (!dev_audio->Play_InfoAudio()) {
            ESP_LOGE(TAG, "Cannot open audio playback");
            continue;
        }
        int size = dev_audio->Get_MusicSizt(command);
        uint8_t *data = dev_audio->Get_MusicData(command);
        for (int offset = 0; data && offset < size;) {
            uint32_t replacement;
            if (xTaskNotifyWait(0, UINT32_MAX, &replacement, 0) == pdTRUE) {
                command = replacement;
                pending = true;
                break;
            }
            const int chunk = std::min(256, size - offset);
            if (dev_audio->Play_BackWrite(data + offset, chunk) != ESP_CODEC_DEV_OK) {
                ESP_LOGE(TAG, "Audio write failed");
                break;
            }
            offset += chunk;
        }
        // Let the final DMA frames play, but allow a new selection to interrupt
        // this tail immediately. Only the audio task owns codec open/close.
        if (!pending && xTaskNotifyWait(0, UINT32_MAX, &command, pdMS_TO_TICKS(150)) == pdTRUE) {
            pending = true;
        }
        dev_audio->Close_Play();
    }
}

static esp_err_t save_selection(uint8_t mode) {
    nvs_handle_t handle;
    esp_err_t err = nvs_open("PhotoPainter", NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;
    err = nvs_set_u8(handle, "PhotPainterMode", mode);
    if (err == ESP_OK) err = nvs_set_u8(handle, "Mode_Flag", 0x01);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}

static void selection_user_Task(void*) {
    ModeSelectionState state;
    request_prompt(0);
    for (;;) {
        button_key1_event_t event;
        xQueueReceive(button_key1_event_queue(), &event, portMAX_DELAY);
        auto action = event.type == BUTTON_KEY1_LONG ? state.LongPress() : state.Click(event.clicks);
        if (action == ModeSelectionState::Action::Next) {
            ESP_LOGI(TAG, "Selected mode %u (1=album, 2=network, 3=Xiaozhi)", state.Selected());
            request_prompt(state.Selected());
        } else if (action == ModeSelectionState::Action::Confirm) {
            request_prompt(AUDIO_STOP);
            if (xSemaphoreTake(audio_stopped, pdMS_TO_TICKS(2000)) != pdTRUE) {
                ESP_LOGW(TAG, "Audio stop acknowledgement timed out");
            }
            esp_err_t err = save_selection(state.Selected());
            if (err == ESP_OK) {
                esp_restart();
            } else {
                ESP_LOGE(TAG, "Cannot save mode: %s", esp_err_to_name(err));
                request_prompt(state.Selected());
            }
        }
    }
}

void Mode_Selection_Init(void) {
    enapwrstate(ALDO1);
    dev_audio = new user_audio_bsp();
    audio_stopped = xSemaphoreCreateBinary();
    ESP_ERROR_CHECK(audio_stopped ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(audio_user_Task, "mode_audio", 6 * 1024, nullptr, 3, &audio_task) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(selection_user_Task, "mode_selection", 4 * 1024, nullptr, 3, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
