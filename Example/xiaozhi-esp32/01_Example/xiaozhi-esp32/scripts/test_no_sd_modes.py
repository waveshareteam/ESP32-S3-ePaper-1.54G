"""Run actual boot routing, common init and Xiaozhi no-SD APIs against host stubs."""
import argparse
from pathlib import Path
import subprocess
import tempfile
from test_voice_standby import function

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    common = function((ROOT/'components/user_app_bsp/user_app.cpp').read_text(), 'uint8_t User_Mode_init(')
    boot = function((ROOT/'main/main.cc').read_text(), 'extern "C" void app_main(')
    xiao = (ROOT/'components/user_app_bsp/mode_src/xiaozhi_mode.cpp').read_text()
    functions = '\n'.join(function(xiao, signature) for signature in [
        'bool User_xiaozhi_select_image(', 'bool User_xiaozhi_set_loop(',
        'bool User_xiaozhi_set_interval(', 'void User_xiaozhi_app_init('])
    harness = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "album_playback_state.h"
#define ESP_OK 0
#define ESP_ERR_NO_MEM -1
#define ESP_ERR_NVS_NO_FREE_PAGES -2
#define ESP_ERR_NVS_NEW_VERSION_FOUND -3
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
#define NVS_READWRITE 1
#define pdPASS 1
#define portMAX_DELAY 0xffffffff
using esp_err_t=int;using nvs_handle_t=int;
static const char *TAG="test";
static bool mounted;
static uint8_t saved_mode;
static void *card_host;
static int epaper_gui_semapHandle,epaper_groups,album_mutex,album_task,sdcard_bmp_Quantity;
static int voice,basic,network,menu,buttons,panel,scans,notify;
static AlbumPlaybackState playback;
static std::vector<std::string> tasks;
static void i2c_master_Init(){}
static int rtc_wakeup_clear(){return 0;}
static void axp_init(){}
static int _sdcard_init(){card_host=mounted?(void*)1:nullptr;return mounted;}
static int xSemaphoreCreateMutex(){return 1;}
static int xSemaphoreTake(int,int){return 1;}
static int xSemaphoreGive(int){return 1;}
static int xEventGroupCreate(){return 1;}
static void EPD_Init(int){++panel;}
static void button_Init(bool){++buttons;}
static void key1_button_user_Task(void*){}
static void key_wakeUp_user_Task(void*){}
static void gui_user_Task(void*){}
static int xTaskCreate(void(*)(void*),const char *name,int,void*,int,int *handle){tasks.push_back(name);if(handle)*handle=1;return 1;}
static void xTaskNotifyGive(int handle){assert(handle);++notify;}
static uint32_t album_now(){return 100;}
static void list_scan_album_dir(const char *path){assert(card_host && !strcmp(path,"/sdcard/img"));++scans;}
static int list_iterator(){return 3;}
void User_xiaozhi_app_init();
struct Application {static Application& GetInstance(){static Application a;return a;} void Start(){++voice;User_xiaozhi_app_init();}};
static void User_Basic_mode_app_init(){++basic;}
static void User_Network_mode_app_init(){++network;}
static void Mode_Selection_Init(){++menu;}
static void led_init(){}
static int esp_event_loop_create_default(){return 0;}
static int nvs_flash_init(){return 0;}
static int nvs_flash_erase(){return 0;}
static int nvs_open(const char*,int,int *handle){*handle=1;return 0;}
static int nvs_get_u8(int,const char *key,uint8_t *out){*out=!strcmp(key,"PhotPainterMode")?saved_mode:1;return 0;}
static int nvs_set_u8(int,const char*,uint8_t){return 0;}
static int nvs_commit(int){return 0;}
static void nvs_close(int){}
''' + common + functions + boot + r'''
int main(){
    for(bool with_sd:{false,true}) for(int mode=1;mode<=4;++mode){
        mounted=with_sd;saved_mode=mode;
        voice=basic=network=menu=buttons=panel=scans=notify=0;
        album_task=sdcard_bmp_Quantity=0;playback=AlbumPlaybackState{};tasks.clear();
        app_main();
        assert(buttons==1);
        assert(panel==(mode==1 || (with_sd && mode!=4)));
        assert(voice==(mode==3) && basic==(mode==1) && network==(mode==2) && menu==(mode==4));
        bool key_task=std::find(tasks.begin(),tasks.end(),"key1_button_user_Task")!=tasks.end();
        assert(key_task==(mode!=4));
        if(mode==3){
            assert(scans==with_sd && sdcard_bmp_Quantity==(with_sd?3:0));
            assert((album_task!=0)==with_sd);
            if(!with_sd){
                assert(!User_xiaozhi_select_image(1));
                assert(!User_xiaozhi_set_loop(true));
                assert(!User_xiaozhi_set_interval(300));
                assert(User_xiaozhi_set_loop(false) && notify==0);
            }
        }
    }
    puts("PASS: all saved modes boot with/without SD; KEY1 survives mount failure; voice starts without SD; zero-image controls reject unavailable actions without null task notifications");
}
'''
    with tempfile.TemporaryDirectory(prefix='no-sd-test-', dir=ROOT) as temporary:
        path = Path(temporary)
        cpp = path/'test.cpp'
        cpp.write_text(harness)
        exe = path/'test.exe'
        subprocess.run([args.cxx, '-std=c++14', '-I'+str(ROOT/'components/user_app_bsp/mode_src'), str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
