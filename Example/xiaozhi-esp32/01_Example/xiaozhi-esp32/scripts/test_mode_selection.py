"""Host tests for the real menu state machine, audio loop and NVS save helper."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    source = (ROOT/'components/user_app_bsp/mode_src/Mode_Selection.cpp').read_text()
    audio = source[source.index('static void audio_user_Task'):source.index('static esp_err_t save_selection')]
    save = source[source.index('static esp_err_t save_selection'):source.index('static void selection_user_Task')]
    harness = r'''
#include <algorithm>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <vector>
#include <functional>
#include "mode_selection_state.h"
#define ESP_LOGE(...) ((void)0)
#define ESP_CODEC_DEV_OK 0
#define pdTRUE 1
#define portMAX_DELAY UINT32_MAX
#define pdMS_TO_TICKS(ms) (ms)
#define ESP_OK 0
#define NVS_READWRITE 1
static const char *TAG="test";
static constexpr uint32_t AUDIO_STOP=UINT32_MAX;
static int audio_stopped,acknowledgements;
static int64_t notification=-1;
struct Idle {};
static void notify(uint32_t value) { notification=value; }
static int xTaskNotifyWait(uint32_t,uint32_t,uint32_t *out,uint32_t timeout) {
    if(notification>=0) { *out=(uint32_t)notification;notification=-1;return 1; }
    if(timeout==portMAX_DELAY) throw Idle{};
    return 0;
}
static void xSemaphoreGive(int) { ++acknowledgements; }
static std::function<void(int,int)> on_write;
static std::vector<int> written_prompts,chunk_sizes;
struct user_audio_bsp {
    bool opened=false;int prompt=0,writes=0;uint8_t data[1024]={0};
    int Play_InfoAudio() { assert(!opened);opened=true;writes=0;return 1; }
    int Close_Play() {opened=false;return 1;}
    int Get_MusicSizt(int value) {prompt=value;return 300;}
    uint8_t *Get_MusicData(int) {return data;}
    int Play_BackWrite(void *ptr,uint32_t size) {
        assert(opened);auto offset=(uint8_t*)ptr-data;
        assert(offset>=0 && offset+size<=300);assert(size<=256);
        written_prompts.push_back(prompt);chunk_sizes.push_back(size);
        ++writes;if(on_write) on_write(prompt,writes);return 0;
    }
};
static user_audio_bsp device,*dev_audio=&device;
typedef int esp_err_t;
typedef int nvs_handle_t;
static int fail_step=0,nvs_step=0,closes=0,commits=0;
static std::vector<int> stored;
static int nvs_open(const char*,int,nvs_handle_t *out) {*out=1;return ++nvs_step==fail_step ? -1:0;}
static int nvs_set_u8(int,const char*,uint8_t value) {stored.push_back(value);return ++nvs_step==fail_step ? -1:0;}
static int nvs_commit(int) {++commits;return ++nvs_step==fail_step ? -1:0;}
static void nvs_close(int) {++closes;}
''' + audio + save + r'''
static void run_audio() { try {audio_user_Task(nullptr);}catch(const Idle&){} }
static void reset_audio() {
    notification=-1;acknowledgements=0;device.opened=false;
    written_prompts.clear();chunk_sizes.clear();on_write=nullptr;
}
static void state_tests() {
    using A=ModeSelectionState::Action;
    ModeSelectionState state;
    assert(state.Selected()==0 && state.LongPress()==A::None);
    for(int expected: {1,2,3,1}) {
        assert(state.Click(1)==A::Next && state.Selected()==expected);
    }
    assert(state.Click(2)==A::Next && state.Selected()==3);
    assert(state.Click(3)==A::Next && state.Selected()==3);
    assert(state.Click(0)==A::None);
    assert(state.LongPress()==A::Confirm); // No release event is required.

}
static void audio_tests() {
    reset_audio();notify(0);
    on_write=[](int prompt,int count) {
        if(prompt==0 && count==1) notify(1);
        if(prompt==1 && count==1) {notify(2);notify(3);} // Only latest selection is played.
    };
    run_audio();
    assert((written_prompts==std::vector<int>{0,1,3,3}));
    assert((chunk_sizes==std::vector<int>{256,256,256,44}));assert(!device.opened);
    reset_audio();notify(2);
    on_write=[](int,int count) {if(count==1) notify(AUDIO_STOP);};
    run_audio();assert(written_prompts.size()==1 && acknowledgements==1 && !device.opened);
    reset_audio();notify(AUDIO_STOP);run_audio();
    assert(written_prompts.empty() && acknowledgements==1);
    reset_audio();notify(1);run_audio();
    assert((written_prompts==std::vector<int>{1,1})); // Idle must not repeat the clip.
}
static void save_tests() {
    for(int mode: {1,2,3}) {
        fail_step=0;nvs_step=closes=commits=0;stored.clear();
        assert(save_selection(mode)==0);
        assert((stored==std::vector<int>{mode,1}) && closes==1 && commits==1);
    }
    for(int fail=1;fail<=4;fail++) {
        fail_step=fail;nvs_step=closes=commits=0;stored.clear();
        assert(save_selection(2)!=0);assert(closes==(fail==1 ? 0:1));
    }
}
int main() {
    state_tests();audio_tests();save_tests();
    puts("PASS: single/double/multiple click mode cycle, immediate long confirmation, real audio preemption/latest-only/stop, PCM tail bounds, NVS success/failure cleanup");
}
'''
    with tempfile.TemporaryDirectory(prefix='mode-test-', dir=ROOT) as temp:
        directory = Path(temp)
        cpp = directory/'test.cpp'
        cpp.write_text(harness)
        exe = directory/'test.exe'
        subprocess.run([args.cxx, '-std=c++14', '-I'+str(ROOT/'components/user_app_bsp/mode_src'), str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
    common = (ROOT/'components/user_app_bsp/user_app.cpp').read_text()
    assert 'nvs_get_u8' not in common
    assert 'if (startup_mode != 0x04)' in common
    assert 'gpio_get_level(GPIO_NUM_4)' not in source
    assert 'xEventGroupWaitBits(audio_groups' not in source
    print('PASS: menu/common KEY1 ownership separated; removed wrong GPIO4 stop condition and stale audio event bits')


if __name__ == '__main__':
    main()
