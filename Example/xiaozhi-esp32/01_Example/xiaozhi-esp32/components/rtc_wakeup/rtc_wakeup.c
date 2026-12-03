#include "rtc_wakeup.h"
#include <stdbool.h>
#include <string.h>
#include "i2c_bsp.h"

// PCF85063A datasheet sections 7.2.2 and 7.5:
// https://www.nxp.com/docs/en/data-sheet/PCF85063A.pdf
enum { CTRL1=0x00, CTRL2=0x01, SECONDS=0x04, ALARM=0x0b, TIMER_MODE=0x11 };
static esp_err_t read_reg(uint8_t reg, uint8_t *data, size_t size) {
    if (!rtc_dev_handle) return ESP_ERR_INVALID_STATE;
    return i2c_master_transmit_receive(rtc_dev_handle,&reg,1,data,size,200);
}
static esp_err_t write_reg(uint8_t reg, const uint8_t *data, size_t size) {
    if (!rtc_dev_handle || size>7) return ESP_ERR_INVALID_ARG;
    uint8_t bytes[8]; bytes[0]=reg; memcpy(bytes+1,data,size);
    return i2c_master_transmit(rtc_dev_handle,bytes,size+1,200);
}

esp_err_t rtc_wakeup_clear(void) {
    uint8_t ctrl1,ctrl2,timer;
    esp_err_t err=read_reg(TIMER_MODE,&timer,1);
    if (err!=ESP_OK) return err;
    timer &= ~0x07; // Disable TE/TIE and pulse mode.
    if ((err=write_reg(TIMER_MODE,&timer,1))!=ESP_OK) return err;
    if ((err=read_reg(CTRL2,&ctrl2,1))!=ESP_OK) return err;
    ctrl2 &= 0x07; // Disable AIE/MI/HMI, clear retained AF/TF; preserve CLKOUT.
    if ((err=write_reg(CTRL2,&ctrl2,1))!=ESP_OK) return err;
    if ((err=read_reg(CTRL1,&ctrl1,1))!=ESP_OK) return err;
    ctrl1 &= ~0x04; // Disable offset-correction interrupt on the shared INT pin.
    if ((err=write_reg(CTRL1,&ctrl1,1))!=ESP_OK) return err;
    const uint8_t disabled[5]={0x80,0x80,0x80,0x80,0x80};
    if ((err=write_reg(ALARM,disabled,sizeof(disabled)))!=ESP_OK) return err;
    if ((err=read_reg(CTRL2,&ctrl2,1))!=ESP_OK) return err;
    return (ctrl2 & 0xf8) ? ESP_ERR_INVALID_STATE : ESP_OK;
}

static bool bcd(uint8_t encoded,unsigned min,unsigned max,unsigned *value) {
    if ((encoded&15)>9 || (encoded>>4)>9) return false;
    *value=(encoded>>4)*10+(encoded&15);
    return *value>=min && *value<=max;
}
static uint8_t encode(unsigned value) { return (value/10)*16+value%10; }
static unsigned month_days(unsigned year,unsigned month) {
    static const uint8_t lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return lengths[month-1]+(month==2 && year%4==0 && (year%100!=0 || year%400==0));
}

esp_err_t rtc_wakeup_schedule(uint32_t seconds) {
    if (!seconds || seconds>RTC_WAKEUP_MAX_SECONDS) return ESP_ERR_INVALID_ARG;
    esp_err_t err=rtc_wakeup_clear();
    if (err!=ESP_OK) return err;
    uint8_t ctrl1,time[7];
    if ((err=read_reg(CTRL1,&ctrl1,1))!=ESP_OK) return err;
    if (ctrl1&0x20) return ESP_ERR_INVALID_STATE; // STOP set: cannot count time.
    if ((err=read_reg(SECONDS,time,sizeof(time)))!=ESP_OK) return err;
    unsigned second,minute,hour,day,month,year;
    bool hour12=ctrl1&0x02;
    if (!bcd(time[0]&0x7f,0,59,&second) || !bcd(time[1]&0x7f,0,59,&minute) ||
        !bcd(time[2]&(hour12?0x1f:0x3f),hour12?1:0,hour12?12:23,&hour) ||
        !bcd(time[3]&0x3f,1,31,&day) || !bcd(time[5]&0x1f,1,12,&month) ||
        !bcd(time[6],0,99,&year)) return ESP_ERR_INVALID_STATE;
    year+=2000;
    if (day>month_days(year,month)) return ESP_ERR_INVALID_STATE;
    if (hour12) hour=hour%12+((time[2]&0x20)?12:0);
    uint32_t target=hour*3600+minute*60+second+seconds;
    unsigned days=target/86400;
    target%=86400;
    while (days--) {
        if (++day>month_days(year,month)) {
            day=1;
            if (++month>12) { month=1; ++year; }
        }
    }
    if (year>2099) return ESP_ERR_INVALID_SIZE;
    hour=target/3600;
    uint8_t alarms[5]={encode(target%60),encode(target/60%60),encode(hour),encode(day),0x80};
    if (hour12) alarms[2]=encode(hour%12 ? hour%12:12)|((hour>=12)?0x20:0);
    if ((err=write_reg(ALARM,alarms,sizeof(alarms)))!=ESP_OK) return err;
    uint8_t verify[5],ctrl2;
    if ((err=read_reg(ALARM,verify,sizeof(verify)))!=ESP_OK) return err;
    if (memcmp(alarms,verify,sizeof(verify))) return ESP_FAIL;
    if ((err=read_reg(CTRL2,&ctrl2,1))!=ESP_OK) return err;
    ctrl2=(ctrl2&0x07)|0x80; // AIE=1; AF cleared; timer/minute interrupts off.
    if ((err=write_reg(CTRL2,&ctrl2,1))!=ESP_OK) return err;
    if ((err=read_reg(CTRL2,&ctrl2,1))!=ESP_OK) return err;
    // Do not power off if a very short deadline has already fired while arming.
    return (ctrl2&0xf8)==0x80 ? ESP_OK:ESP_ERR_INVALID_STATE;
}
