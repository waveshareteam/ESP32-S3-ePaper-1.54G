"""Exercise actual LED code and both public display refresh paths with fake GPIO/time."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    driver = (ROOT/'components/epaper_port/epaper_port.c').read_text()
    headers = r'''
#pragma once
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define GPIO_MODE_OUTPUT 1
#define GPIO_PULLUP_DISABLE 0
#define GPIO_PULLDOWN_DISABLE 0
#define GPIO_INTR_DISABLE 0
typedef struct {uint64_t pin_bit_mask;int mode,pull_up_en,pull_down_en,intr_type;} gpio_config_t;
typedef struct {void(*callback)(void*);void *arg;int dispatch_method;const char *name;bool skip_unhandled_events;} esp_timer_create_args_t;
typedef void *esp_timer_handle_t;
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
static int lock_depth,levels[64],configs,creates,starts,gpio_writes,completed;
static uint64_t period;
static esp_timer_create_args_t fake_timer;
#define portENTER_CRITICAL(lock) assert(++lock_depth==1)
#define portEXIT_CRITICAL(lock) assert(--lock_depth==0)
static int gpio_set_level(int pin,int level){assert(pin==47 || pin==48);levels[pin]=level;++gpio_writes;return 0;}
static int gpio_config(const gpio_config_t *cfg){assert(cfg->pin_bit_mask==((1ULL<<47)|(1ULL<<48)));assert(cfg->mode==GPIO_MODE_OUTPUT);++configs;return 0;}
static int esp_timer_create(const esp_timer_create_args_t *timer,void **handle){fake_timer=*timer;*handle=&fake_timer;++creates;return 0;}
static int esp_timer_start_periodic(void*,uint64_t interval){period=interval;++starts;return 0;}
'''
    harness = r'''
#include <stdio.h>
#include "led_bsp.c"
typedef uint8_t UBYTE;
typedef uint16_t UWORD;
#define EPD_WIDTH 400
#define EPD_HEIGHT 400
static int sent;
static void EPD_SendCommand_0(UBYTE){assert(refresh_depth>0);}
static void EPD_SendCommand_1(UBYTE){assert(refresh_depth>0);}
static void EPD_SendData_0(UBYTE){assert(refresh_depth>0);++sent;}
static void EPD_SendData_1(UBYTE){assert(refresh_depth>0);++sent;}
static void DEV_Delay_ms(int){assert(refresh_depth>0);}
static void EPD_TurnOnDisplay(){
    // Simulate the hardware BUSY interval. The LED must remain active until return.
    assert(refresh_depth>0);
    for(int i=0;i<5;++i){fake_timer.callback(nullptr);assert(levels[47]==1);}
    completed++;
}
''' + function(driver, 'void EPD_Clear(') + '\n' + function(driver, 'void EPD_Display(') + r'''
int main(){
    led_refresh_begin();led_refresh_end();assert(!gpio_writes);
    led_init();assert(levels[47]==1 && levels[48]==0 && period==250000);
    led_init();assert(configs==1 && creates==1 && starts==1);
    int idle_writes=gpio_writes;
    for(int i=0;i<10;i++)fake_timer.callback(nullptr);
    assert(gpio_writes==idle_writes);
    led_refresh_begin();assert(levels[48]==1);
    fake_timer.callback(nullptr);assert(levels[48]==0 && levels[47]==1);
    fake_timer.callback(nullptr);assert(levels[48]==1);
    led_refresh_begin();led_refresh_end();assert(refresh_depth==1);
    fake_timer.callback(nullptr);assert(levels[48]==0);
    led_refresh_end();assert(!refresh_depth && levels[48]==0);
    led_refresh_end();fake_timer.callback(nullptr);assert(!refresh_depth && levels[48]==0);
    static UBYTE pixels[80000];
    EPD_Display(pixels);assert(completed==1 && sent>80000 && !refresh_depth && levels[48]==0);
    EPD_Clear(1);assert(completed==2 && !refresh_depth && levels[48]==0);
    fake_timer.callback(nullptr);assert(levels[48]==0 && levels[47]==1 && !lock_depth);
    puts("PASS: active-high GPIO47/48, red on at startup, idempotent init, 250ms blink, idle/no late relight, nested refresh, Display/Clear cover pixel transfer and BUSY completion");
}
'''
    with tempfile.TemporaryDirectory(prefix='led-test-', dir=ROOT) as temporary:
        path = Path(temporary)
        (path/'stubs.h').write_text(headers)
        for name in ['driver/gpio.h', 'esp_err.h', 'esp_timer.h', 'freertos/FreeRTOS.h']:
            header = path/name
            header.parent.mkdir(parents=True, exist_ok=True)
            header.write_text('#include "stubs.h"\n')
        cpp = path/'test.cpp'
        cpp.write_text(harness)
        exe = path/'test.exe'
        subprocess.run([args.cxx, '-std=gnu++14', '-I'+str(path), '-I'+str(ROOT/'components/led_bsp'), str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
