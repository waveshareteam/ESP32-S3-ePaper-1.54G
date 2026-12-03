"""Run the actual AXP getter and renamed board override with checked I2C stubs."""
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
    component = ROOT/'components/axpPower'
    getter = function((component/'axp_prot.cpp').read_text(), 'bool axp_get_battery_status(')
    board = function((ROOT/'main/boards/waveshare-s3-ePaper-1.69-ER2/waveshare-s3-ePaper-1.69-ER2.cc').read_text(), 'bool GetBatteryLevel(')
    harness = r'''
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "axp_prot.h"
#include "REG/AXP2101Constants.h"
#define ESP_OK 0
static bool axp_ready=true;
static void *axp2101_dev_handle=(void*)1;
static uint8_t present=8,state=0,percent=50;
static int calls=0,fail_at=0;
static int i2c_master_transmit_receive(void *handle,const uint8_t *reg,size_t n,uint8_t *out,size_t size,int timeout) {
    assert(handle==axp2101_dev_handle && n==1 && timeout==100);
    if(++calls==fail_at)return -1;
    if(*reg==XPOWERS_AXP2101_STATUS1){assert(size==2);out[0]=present;out[1]=state;}
    else {assert(*reg==XPOWERS_AXP2101_BAT_PERCENT_DATA && size==1);*out=percent;}
    return 0;
}
''' + getter + r'''
struct Base { virtual bool GetBatteryLevel(int&,bool&,bool&){return false;} };
struct Board : Base {
''' + board + r'''
};
static void reset(){axp_ready=true;axp2101_dev_handle=(void*)1;present=8;state=0;percent=50;calls=fail_at=0;}
int main(){
    Board board;Base &base=board;
    for(int p=0;p<=100;++p) for(int charge=0;charge<4;++charge){
        reset();percent=p;state=(charge<<5)|0x15;
        int level=-9;bool charging=true,discharging=true;
        assert(base.GetBatteryLevel(level,charging,discharging));
        assert(level==p && charging==(charge==1) && discharging==(charge==2) && calls==2);
    }
    for(int fault=1;fault<=5;++fault){
        reset();
        if(fault<=2)fail_at=fault;
        if(fault==3)present=0;
        if(fault==4)percent=101;
        if(fault==5)percent=255;
        int level=88;bool charging=true,discharging=true;
        assert(!base.GetBatteryLevel(level,charging,discharging));
        assert(level==-1 && !charging && !discharging);
        if(fault==3)assert(calls==1);
    }
    reset();axp_ready=false;axp_battery_status_t value;
    assert(!axp_get_battery_status(&value) && !calls && value.level==-1);
    reset();axp2101_dev_handle=nullptr;assert(!axp_get_battery_status(&value) && !calls);
    reset();assert(!axp_get_battery_status(nullptr) && !calls);
    puts("PASS: actual board virtual override, 0..100% and charge/discharge states, missing battery, invalid percent, I2C errors, uninitialized PMIC and safe unavailable outputs");
}
'''
    with tempfile.TemporaryDirectory(prefix='battery-test-', dir=ROOT) as temporary:
        path = Path(temporary)
        cpp = path/'test.cpp'
        cpp.write_text(harness)
        exe = path/'test.exe'
        subprocess.run([args.cxx, '-std=c++14', '-I'+str(component), '-I'+str(component/'src'), str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
