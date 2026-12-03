"""Test actual PCF85063 alarm and AXP wakeup code against I2C register models."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import json

ROOT=Path(__file__).resolve().parents[1]


def function(source, signature):
    start=source.index(signature)
    index=source.index('{',start)+1
    depth=1
    while depth:
        depth+=(source[index]=='{')-(source[index]=='}')
        index+=1
    return source[start:index]


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--cxx',default='g++')
    args=parser.parse_args()
    rtc=ROOT/'components/rtc_wakeup'
    axp=function((ROOT/'components/axpPower/axp_prot.cpp').read_text(),'bool axp_prepare_rtc_wakeup(')
    basic_source=(ROOT/'components/user_app_bsp/mode_src/Basic_mode.cpp').read_text()
    prepare=function(basic_source,'static esp_err_t prepare_basic_poweroff(')
    config=function(basic_source,'static uint32_t read_basic_interval(').replace('/sdcard/img/config.txt','config.txt')
    idf=Path(json.loads((ROOT/'build/project_description.json').read_text())['idf_path'])
    cjson=idf/'components/json/cJSON'
    with tempfile.TemporaryDirectory(prefix='rtc-test-',dir=ROOT) as temporary:
        p=Path(temporary)
        (p/'esp_err.h').write_text('''#pragma once
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_ARG -2
#define ESP_ERR_INVALID_STATE -3
#define ESP_ERR_INVALID_SIZE -4
''')
        (p/'i2c_bsp.h').write_text('''#pragma once
#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"
extern void *rtc_dev_handle;
int i2c_master_transmit_receive(void*,const uint8_t*,size_t,uint8_t*,size_t,int);
int i2c_master_transmit(void*,const uint8_t*,size_t,int);
''')
        harness=r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "cJSON.h"
#define ESP_LOGW(...) ((void)0)
#include "rtc_wakeup.c"
#define XPOWERS_AXP2101_SLEEP_WAKEUP_CTRL 0x26
void *rtc_dev_handle=(void*)1;
static void *axp2101_dev_handle=(void*)2;
static bool axp_ready=true;
static void *card_host=(void*)3;
static uint8_t rtc_regs[18],axp_control;
static int operation=0,fail_at=0,drop_write=-1;
int i2c_master_transmit_receive(void *dev,const uint8_t *address,size_t n,uint8_t *out,size_t size,int timeout) {
    assert(n==1);if(++operation==fail_at)return ESP_FAIL;
    if(dev==rtc_dev_handle) {assert(timeout==200 && *address+size<=18);memcpy(out,rtc_regs+*address,size);}
    else {assert(dev==axp2101_dev_handle && timeout==100 && *address==0x26 && size==1);*out=axp_control;}
    return ESP_OK;
}
int i2c_master_transmit(void *dev,const uint8_t *bytes,size_t size,int timeout) {
    if(++operation==fail_at)return ESP_FAIL;
    if(dev==rtc_dev_handle) {
        assert(timeout==200 && bytes[0]+size-1<=18);
        if(bytes[0]!=drop_write)memcpy(rtc_regs+bytes[0],bytes+1,size-1);
    } else {assert(dev==axp2101_dev_handle && timeout==100 && bytes[0]==0x26 && size==2);axp_control=bytes[1];}
    return ESP_OK;
}
''' + axp + config + prepare + r'''
static void config_tests() {
    remove("config.txt");assert(read_basic_interval()==780);
    struct Case {const char *text;uint32_t seconds;};
    const Case cases[]={
        {"{\"timer\":256}",256},{"{\"timer\":1}",1},
        {"{\"timer\":2332800}",2332800},
        {"{\"timer\":300,\"ai_model\":\"\",\"ai_url\":\"\",\"ai_key\":\"\"}",300},
        {"{\"timer\":0}",780},{"{\"timer\":-1}",780},
        {"{\"timer\":2332801}",780},{"{\"timer\":300.5}",780},
        {"{\"timer\":\"300\"}",780},{"{}",780},{"broken",780},
        {"{\"timer\":300}garbage",780}
    };
    for(const auto &item:cases){FILE *f=fopen("config.txt","wb");assert(f);fputs(item.text,f);fclose(f);assert(read_basic_interval()==item.seconds);}
    FILE *f=fopen("config.txt","wb");for(int i=0;i<1024;i++)fputc(' ',f);fclose(f);
    assert(read_basic_interval()==780);
}
static void reset() {
    memset(rtc_regs,0,sizeof(rtc_regs));operation=fail_at=0;drop_write=-1;
    rtc_dev_handle=(void*)1;axp2101_dev_handle=(void*)2;axp_ready=true;axp_control=0x09;
    rtc_regs[0]=4;rtc_regs[1]=0xff;rtc_regs[0x11]=0x1f;
    const uint8_t now[7]={0x56,0x34,0x12,0x17,0x02,0x11,0x26};
    memcpy(rtc_regs+4,now,7);
}
static void alarm(uint32_t seconds,uint8_t second,uint8_t minute,uint8_t hour,uint8_t day) {
    uint8_t saved[7];memcpy(saved,rtc_regs+4,7);
    assert(rtc_wakeup_schedule(seconds)==ESP_OK);
    assert(rtc_regs[0x0b]==second && rtc_regs[0x0c]==minute && rtc_regs[0x0d]==hour && rtc_regs[0x0e]==day && rtc_regs[0x0f]==0x80);
    assert(rtc_regs[1]==0x87 && rtc_regs[0x11]==0x18 && rtc_regs[0]==0);
    assert(!memcmp(saved,rtc_regs+4,7)); // Never reset the retained RTC calendar.
}
int main() {
    config_tests();
    reset();assert(rtc_wakeup_clear()==ESP_OK);
    assert(rtc_regs[1]==7 && rtc_regs[0x11]==0x18 && rtc_regs[0]==0);
    for(int i=0x0b;i<=0x0f;i++)assert(rtc_regs[i]==0x80);
    reset();alarm(780,0x56,0x47,0x12,0x17);
    reset();alarm(256,0x12,0x39,0x12,0x17); // No rounding to five minutes.
    reset();rtc_regs[4]=0x59;rtc_regs[5]=0x59;rtc_regs[6]=0x23;
    alarm(1,0,0,0,0x18);
    reset();rtc_regs[7]=0x31;rtc_regs[9]=0x12;
    alarm(86400,0x56,0x34,0x12,1);
    reset();rtc_regs[7]=0x28;rtc_regs[9]=2;rtc_regs[10]=0x28;
    alarm(86400,0x56,0x34,0x12,0x29);
    reset();rtc_regs[7]=0x28;rtc_regs[9]=2;
    alarm(86400,0x56,0x34,0x12,1);
    reset();rtc_regs[0]=6;rtc_regs[6]=0x31;
    assert(rtc_wakeup_schedule(3600)==ESP_OK && rtc_regs[0x0d]==0x12 && rtc_regs[0]==2); // 11 PM -> 12 AM.
    reset();assert(rtc_wakeup_schedule(RTC_WAKEUP_MAX_SECONDS)==ESP_OK);
    int operations=operation;
    for(int failure=1;failure<=operations;failure++) {
        reset();fail_at=failure;assert(rtc_wakeup_schedule(RTC_WAKEUP_MAX_SECONDS)!=ESP_OK);
    }
    reset();assert(rtc_wakeup_schedule(0)==ESP_ERR_INVALID_ARG && operation==0);
    assert(rtc_wakeup_schedule(RTC_WAKEUP_MAX_SECONDS+1)==ESP_ERR_INVALID_ARG && operation==0);
    reset();rtc_regs[0]=0x20;assert(rtc_wakeup_schedule(780)==ESP_ERR_INVALID_STATE);
    reset();rtc_regs[5]=0x6a;assert(rtc_wakeup_schedule(780)==ESP_ERR_INVALID_STATE);
    reset();rtc_regs[7]=0x31;rtc_regs[9]=2;assert(rtc_wakeup_schedule(780)==ESP_ERR_INVALID_STATE);
    reset();rtc_regs[7]=0x31;rtc_regs[9]=0x12;rtc_regs[10]=0x99;assert(rtc_wakeup_schedule(86400)==ESP_ERR_INVALID_SIZE);
    reset();drop_write=0x0b;assert(rtc_wakeup_schedule(780)==ESP_FAIL);
    reset();rtc_dev_handle=nullptr;assert(rtc_wakeup_clear()!=ESP_OK);
    reset();assert(axp_prepare_rtc_wakeup() && axp_control==0x1b);
    for(int failure=1;failure<=3;failure++){reset();fail_at=failure;assert(!axp_prepare_rtc_wakeup());}
    reset();axp_ready=false;assert(!axp_prepare_rtc_wakeup() && operation==0);
    reset();card_host=nullptr;axp_ready=false;
    assert(prepare_basic_poweroff(780)==ESP_OK && rtc_regs[1]==7 && axp_control==9);
    for(int i=0x0b;i<=0x0f;i++)assert(rtc_regs[i]==0x80);
    reset();card_host=nullptr;fail_at=1;assert(prepare_basic_poweroff(780)!=ESP_OK);
    reset();card_host=(void*)3;assert(prepare_basic_poweroff(780)==ESP_OK);
    assert(axp_control==0x1b && rtc_regs[1]==0x87 && rtc_regs[0x0c]==0x47);
    puts("PASS: no-SD poweroff clears all alarms without enabling AXP RTC wakeup; SD retains scheduled playback");
    puts("PASS: retained RTC flag cleanup, second-accurate alarms, midnight/month/year/leap/12h rollover, 27-day range, I2C failures/readback and AXP IRQ wakeup bits");
}
'''
        cpp=p/'test.cpp';cpp.write_text(harness)
        exe=p/'test.exe'
        subprocess.run([args.cxx,'-std=c++14','-I'+str(p),'-I'+str(rtc),'-I'+str(cjson),str(cpp),str(cjson/'cJSON.c'),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],cwd=p,check=True)
    basic=(ROOT/'components/user_app_bsp/mode_src/Basic_mode.cpp').read_text()
    common=(ROOT/'components/user_app_bsp/user_app.cpp').read_text()
    assert 'esp_deep_sleep_start' not in basic and 'esp_sleep_enable' not in basic
    assert 'RTC_DATA_ATTR' not in basic
    init=common[common.index('uint8_t User_Mode_init'):]
    assert init.index('i2c_master_Init') < init.index('rtc_wakeup_clear') < init.index('axp_init')
    shutdown=basic[basic.index('static void default_sleep_user_Task'):]
    assert shutdown.index('prepare_basic_poweroff') < shutdown.index('axp_pwr_off')
    assert 'User_Mode_switch_pending()' in shutdown
    print('PASS: basic-mode PMIC shutdown replaces ESP sleep; RTC clear-before-PMIC boot order and mode-switch coordination')
    print('PASS: actual SD timer parser: seconds, legacy AI fields, missing/malformed/oversized/fractional/out-of-range config')


if __name__=='__main__':main()
