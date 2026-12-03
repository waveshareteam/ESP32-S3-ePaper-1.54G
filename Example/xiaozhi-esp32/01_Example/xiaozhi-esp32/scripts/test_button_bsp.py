"""Compile the real button adapter and inject Espressif button callbacks."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    common = r'''
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <assert.h>
typedef int EventGroupHandle_t;
typedef int QueueHandle_t;
typedef int button_event_t;
enum {BUTTON_PRESS_DOWN, BUTTON_PRESS_UP, BUTTON_SINGLE_CLICK, BUTTON_DOUBLE_CLICK,
      BUTTON_PRESS_REPEAT_DONE, BUTTON_LONG_PRESS_START, BUTTON_PRESS_REPEAT, BUTTON_LONG_PRESS_UP};
typedef void (*button_cb_t)(void*,void*);
struct Device {int gpio,active;button_event_t event;uint8_t repeats;button_cb_t cb[8];};
typedef Device *button_handle_t;
typedef struct {uint16_t long_press_time,short_press_time;} button_config_t;
typedef struct {int gpio_num;int active_level;bool enable_power_save,disable_pull;} button_gpio_config_t;
#define pdTRUE 1
#define ESP_OK 0
#define ESP_ERR_NO_MEM -1
#define GPIO_NUM_1 1
#define ESP_LOGW(...) ((void)0)
#define ESP_ERROR_CHECK(x) assert((x)==0)
int xEventGroupCreate(); int xQueueCreate(int,size_t); int xQueueSend(int,const void*,int);
void xEventGroupSetBits(int,uint32_t); int gpio_get_level(int);
int iot_button_new_gpio_device(const button_config_t*,const button_gpio_config_t*,button_handle_t*);
int iot_button_register_cb(button_handle_t,int,const void*,button_cb_t,void*);
int iot_button_get_event(void*); uint8_t iot_button_get_repeat(void*);
'''
    harness = r'''
#include "button_bsp.h"
#include <stdio.h>
static Device devices[3];static int created,groups,level=1,queued;
static uint32_t bits[8];static button_key1_event_t events[16];
int xEventGroupCreate(){return ++groups;}
int xQueueCreate(int capacity,size_t size){assert(capacity==16 && size==sizeof(button_key1_event_t));return 1;}
int xQueueSend(int,const void *event,int timeout){assert(!timeout);events[queued++]=*(const button_key1_event_t*)event;return 1;}
void xEventGroupSetBits(int group,uint32_t value){bits[group]|=value;}
int gpio_get_level(int){return level;}
int iot_button_new_gpio_device(const button_config_t *cfg,const button_gpio_config_t *gpio,button_handle_t *out){
    assert(cfg->long_press_time==1000 && cfg->short_press_time==250);
    assert(created<3);auto &dev=devices[created++];dev={};dev.gpio=gpio->gpio_num;dev.active=gpio->active_level;*out=&dev;return 0;
}
int iot_button_register_cb(button_handle_t dev,int event,const void*,button_cb_t cb,void*){dev->cb[event]=cb;return 0;}
int iot_button_get_event(void *ptr){return ((Device*)ptr)->event;}
uint8_t iot_button_get_repeat(void *ptr){return ((Device*)ptr)->repeats;}
#include "button_bsp.c"
static void fire(int index,int event,int repeats=1){auto &dev=devices[index];dev.event=event;dev.repeats=repeats;assert(dev.cb[event]);dev.cb[event](&dev,nullptr);}
static void reset(bool menu,bool held){created=groups=queued=0;level=held?0:1;for(auto &b:bits)b=0;button_Init(menu);assert(created==3);assert(devices[0].gpio==0 && devices[1].gpio==1 && devices[2].gpio==21 && devices[2].active==1);assert(button_boot_handle()==&devices[0]);}
int main(){
    reset(false,false);fire(1,BUTTON_PRESS_DOWN);fire(1,BUTTON_LONG_PRESS_START);
    assert(bits[key_groups] & (1<<1)); // Fired while still held, before PRESS_UP.
    assert(!devices[1].cb[BUTTON_LONG_PRESS_UP]);
    reset(false,true);fire(1,BUTTON_PRESS_DOWN);fire(1,BUTTON_LONG_PRESS_START);
    assert(!bits[key_groups]);fire(1,BUTTON_PRESS_UP);fire(1,BUTTON_SINGLE_CLICK);assert(!bits[key_groups]);
    fire(1,BUTTON_PRESS_DOWN);fire(1,BUTTON_LONG_PRESS_START);assert(bits[key_groups]&(1<<1));
    reset(true,false);fire(1,BUTTON_PRESS_DOWN);fire(1,BUTTON_PRESS_UP);fire(1,BUTTON_SINGLE_CLICK);fire(1,BUTTON_PRESS_REPEAT_DONE);
    assert(queued==1 && events[0].clicks==1);
    fire(1,BUTTON_DOUBLE_CLICK);fire(1,BUTTON_PRESS_REPEAT_DONE,2);
    assert(queued==2 && events[1].clicks==2);
    fire(1,BUTTON_PRESS_REPEAT_DONE,3);assert(queued==3 && events[2].clicks==3);
    fire(1,BUTTON_PRESS_DOWN);fire(1,BUTTON_LONG_PRESS_START);
    assert(queued==4 && events[3].type==BUTTON_KEY1_LONG);
    fire(0,BUTTON_DOUBLE_CLICK);assert(bits[boot_groups]&(1<<4));
    fire(2,BUTTON_SINGLE_CLICK);assert(bits[pwr_groups]&1);
    puts("PASS: three GPIO devices, shared BOOT handle, immediate held-key long start, reboot-held suppression, queued single/double/multiple clicks, network double-click recovery and power input");
}
'''
    with tempfile.TemporaryDirectory(prefix='button-test-', dir=ROOT) as temporary:
        path = Path(temporary)
        (path/'stubs.h').write_text(common)
        for name in ['freertos/FreeRTOS.h', 'freertos/task.h', 'freertos/event_groups.h',
                     'freertos/queue.h', 'iot_button.h', 'button_gpio.h', 'driver/gpio.h', 'esp_log.h']:
            header = path/name
            header.parent.mkdir(parents=True, exist_ok=True)
            header.write_text('#include "stubs.h"\n')
        cpp = path/'test.cpp'
        cpp.write_text(harness)
        exe = path/'test.exe'
        subprocess.run([args.cxx, '-std=gnu++14', '-I'+str(path), '-I'+str(ROOT/'components/button_bsp'), str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
