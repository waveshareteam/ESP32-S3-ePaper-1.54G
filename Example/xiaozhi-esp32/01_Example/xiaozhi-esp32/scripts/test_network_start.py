"""Run the actual Wi-Fi startup and reconnect callback against host stubs."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    source = (ROOT/'components/http_server_bsp/server_bsp.cpp').read_text()
    actual = source[source.index('static unsigned ap_clients'):source.index('static esp_err_t status_handler')]
    harness = r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
using esp_err_t=int; using esp_event_base_t=int; using esp_netif_t=int;
#define ESP_OK 0
#define ESP_ERR_NO_MEM -1
#define ESP_ERR_TIMEOUT -2
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGE(...) ((void)0)
#define WIFI_EVENT 1
#define IP_EVENT 2
#define WIFI_EVENT_STA_START 3
#define WIFI_EVENT_STA_DISCONNECTED 4
#define IP_EVENT_STA_GOT_IP 5
#define WIFI_EVENT_AP_STACONNECTED 6
#define WIFI_EVENT_AP_STADISCONNECTED 7
#define IP_EVENT_STA_LOST_IP 8
#define ESP_EVENT_ANY_ID -1
#define WIFI_STORAGE_RAM 1
#define WIFI_MODE_STA 1
#define WIFI_MODE_AP 2
#define WIFI_IF_STA 1
#define WIFI_IF_AP 2
#define WIFI_AUTH_WPA2_PSK 3
#define WIFI_INIT_CONFIG_DEFAULT() 0
#define BIT0 1
#define pdTRUE 1
#define pdFALSE 0
#define pdMS_TO_TICKS(x) (x)
using wifi_init_config_t=int;
struct wifi_config_t {struct {uint8_t ssid[33],password[65];int channel,max_connection,authmode;} ap;};
struct esp_netif_ip_info_t {int ip;};
static int next_mode,current_mode,wifi_events,ap_started,sta_started,saves,reconnects,stops,netif;
static bool credentials,connected,sta_connecting;
static bool reported_connected;
static void network_power_connected(bool value){reported_connected=value;}
static const char *TAG="test",*HOSTNAME="test";
static int esp_netif_init(){return 0;}
static int xEventGroupCreate(){return 1;}
static int esp_wifi_init(int*){return 0;}
static int esp_wifi_set_storage(int){return 0;}
static int esp_event_handler_register(int,int,void(*)(void*,int,int32_t,void*),void*){return 0;}
static int esp_wifi_connect(){++reconnects;return 0;}
static void xEventGroupSetBits(int,int){}
static bool sta_config(wifi_config_t*){return credentials;}
static esp_netif_t *esp_netif_create_default_wifi_sta(){return &netif;}
static esp_netif_t *esp_netif_create_default_wifi_ap(){++ap_started;return &netif;}
static int esp_netif_set_hostname(int*,const char*){return 0;}
static int esp_wifi_set_mode(int mode){if(mode==WIFI_MODE_STA)++sta_started;return 0;}
static int esp_wifi_set_config(int,wifi_config_t*){return 0;}
static int esp_wifi_start(){return 0;}
static int esp_wifi_stop(){++stops;return 0;}
static int xEventGroupWaitBits(int,int,int,int,int timeout){assert(timeout==8000);return connected?1:0;}
static int esp_netif_get_ip_info(int*,esp_netif_ip_info_t*){return 0;}
static int mdns_init(){return 0;}
static void mdns_hostname_set(const char*){}
static void mdns_instance_name_set(const char*){}
static void mdns_service_add(void*,const char*,const char*,int,void*,int){}
static void esp_netif_destroy_default_wifi(int*){}
static int save_mode(int){++saves;return 0;}
''' + actual + r'''
static void reset(){next_mode=1;current_mode=0;ap_started=sta_started=saves=reconnects=stops=0;sta_connecting=false;credentials=true;connected=false;}
int main(){
    reset();assert(start_wifi()==ESP_ERR_TIMEOUT);
    assert(!ap_started && !saves && stops==1 && next_mode==1 && !sta_connecting);
    wifi_event(nullptr,WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED,nullptr);assert(!reconnects);
    reset();credentials=false;assert(start_wifi()==ESP_ERR_TIMEOUT);
    assert(!ap_started && !sta_started && !saves && next_mode==1);
    reset();connected=true;assert(start_wifi()==ESP_OK);
    assert(current_mode==1 && sta_connecting && !ap_started);
    wifi_event(nullptr,WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED,nullptr);assert(reconnects==1);
    reset();next_mode=0;assert(start_wifi()==ESP_OK);
    wifi_event(nullptr,WIFI_EVENT,WIFI_EVENT_AP_STACONNECTED,nullptr);assert(reported_connected);
    wifi_event(nullptr,WIFI_EVENT,WIFI_EVENT_AP_STACONNECTED,nullptr);assert(reported_connected);
    wifi_event(nullptr,WIFI_EVENT,WIFI_EVENT_AP_STADISCONNECTED,nullptr);assert(reported_connected);
    wifi_event(nullptr,WIFI_EVENT,WIFI_EVENT_AP_STADISCONNECTED,nullptr);assert(!reported_connected);
    wifi_event(nullptr,IP_EVENT,IP_EVENT_STA_GOT_IP,nullptr);assert(reported_connected);
    wifi_event(nullptr,IP_EVENT,IP_EVENT_STA_LOST_IP,nullptr);assert(!reported_connected);
    assert(ap_started==1 && !sta_started && current_mode==0);
    puts("PASS: STA timeout/missing credentials return without AP or NVS reset; retries stop after failure; connected STA and manually selected AP still work");
}
'''
    with tempfile.TemporaryDirectory(prefix='network-start-', dir=ROOT) as temporary:
        path = Path(temporary)
        cpp = path/'test.cpp'
        cpp.write_text(harness)
        exe = path/'test.exe'
        subprocess.run([args.cxx, '-std=c++14', str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
