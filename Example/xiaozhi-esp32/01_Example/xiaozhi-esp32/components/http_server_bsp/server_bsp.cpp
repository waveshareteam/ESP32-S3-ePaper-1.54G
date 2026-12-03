#include "server_bsp.h"
#include "network_power.h"
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <atomic>
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/semphr.h"
#include "mdns.h"
#include "nvs.h"
#include "ssid_manager.h"

static const char *TAG="network";
EventGroupHandle_t server_groups;
static EventGroupHandle_t wifi_events;
static SemaphoreHandle_t frame_gate;
static uint8_t *frame_data;
static std::atomic<uint8_t> current_mode{0}, next_mode{0};
static std::atomic<bool> sta_connecting{false};
static uint8_t submitted_mode;
static std::atomic<int> transfer_state{0}; // 0 idle, 1 receiving, 2 displaying, 3 done, 4 error
static const char *HOSTNAME="esp32-s3-photopainter-1-69e";

static esp_err_t save_mode(uint8_t mode) {
    nvs_handle_t nvs;
    esp_err_t err=nvs_open("PhotoPainter",NVS_READWRITE,&nvs);
    if (err!=ESP_OK) return err;
    err=nvs_set_u8(nvs,"NetworkMode",mode);
    if (err==ESP_OK) err=nvs_commit(nvs);
    nvs_close(nvs);
    if (err==ESP_OK) next_mode=mode;
    return err;
}

static bool sta_config(wifi_config_t *config) {
    memset(config,0,sizeof(*config));
    const auto &saved=SsidManager::GetInstance().GetSsidList();
    if (!saved.empty()) {
        const auto &item=saved.front();
        memcpy(config->sta.ssid,item.ssid.data(),std::min(item.ssid.size(),sizeof(config->sta.ssid)));
        memcpy(config->sta.password,item.password.data(),std::min(item.password.size(),sizeof(config->sta.password)));
        return config->sta.ssid[0]!=0;
    }
    return esp_wifi_get_config(WIFI_IF_STA,config)==ESP_OK && config->sta.ssid[0]!=0;
}

static unsigned ap_clients;
static void wifi_event(void*,esp_event_base_t base,int32_t id,void*) {
    if (base==WIFI_EVENT) {
        if (id==WIFI_EVENT_STA_DISCONNECTED) network_power_connected(false);
        if (sta_connecting && (id==WIFI_EVENT_STA_START || id==WIFI_EVENT_STA_DISCONNECTED)) esp_wifi_connect();
        if (id==WIFI_EVENT_AP_STACONNECTED) {
            ++ap_clients; network_power_connected(true);
        } else if (id==WIFI_EVENT_AP_STADISCONNECTED) {
            if (ap_clients) --ap_clients;
            network_power_connected(ap_clients != 0);
        }
    }
    if (base==IP_EVENT && id==IP_EVENT_STA_GOT_IP) {
        network_power_connected(true);
        xEventGroupSetBits(wifi_events,BIT0);
    } else if (base==IP_EVENT && id==IP_EVENT_STA_LOST_IP) network_power_connected(false);
}

static esp_err_t start_wifi(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    wifi_events=xEventGroupCreate();
    if (!wifi_events) return ESP_ERR_NO_MEM;
    wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    // Network mode selection is separate from the saved Xiaozhi credentials.
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,wifi_event,nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT,ESP_EVENT_ANY_ID,wifi_event,nullptr));
    if (next_mode==1) {
        wifi_config_t config={};
        if (sta_config(&config)) {
            esp_netif_t *netif=esp_netif_create_default_wifi_sta();
            if (!netif) return ESP_ERR_NO_MEM;
            esp_netif_set_hostname(netif,HOSTNAME);
            current_mode=1;
            sta_connecting=true;
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA,&config));
            ESP_ERROR_CHECK(esp_wifi_start());
            if (xEventGroupWaitBits(wifi_events,BIT0,pdTRUE,pdFALSE,pdMS_TO_TICKS(8000)) & BIT0) {
                esp_netif_ip_info_t ip={};
                esp_netif_get_ip_info(netif,&ip);
                ESP_LOGI(TAG,"STA ready: http://" IPSTR "/index.html",IP2STR(&ip.ip));
                if (mdns_init()==ESP_OK) {
                    mdns_hostname_set(HOSTNAME);
                    mdns_instance_name_set("1.69E PhotoPainter");
                    mdns_service_add(nullptr,"_http","_tcp",80,nullptr,0);
                }
                return ESP_OK;
            }
            sta_connecting=false;
            network_power_connected(false);
            esp_wifi_stop();
            esp_netif_destroy_default_wifi(netif);
        }
        ESP_LOGE(TAG,"STA unavailable; double-click BOOT to restore AP, or long-press KEY1 to change mode");
        return ESP_ERR_TIMEOUT;
    }
    current_mode=0;
    if (!esp_netif_create_default_wifi_ap()) return ESP_ERR_NO_MEM;
    wifi_config_t ap={};
    strcpy((char*)ap.ap.ssid,"ESP32-S3-ePaper-1.69-ER2");
    strcpy((char*)ap.ap.password,"1234567890");
    ap.ap.channel=1; ap.ap.max_connection=4; ap.ap.authmode=WIFI_AUTH_WPA2_PSK;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP,&ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG,"AP ESP32-S3-ePaper-1.69-ER2, password 1234567890, http://192.168.4.1/index.html");
    return ESP_OK;
}

static esp_err_t status_handler(httpd_req_t *req) {
    char json[180];
    snprintf(json,sizeof(json),"{\"mode\":%u,\"nextMode\":%u,\"state\":%d,\"width\":400,\"height\":400}",current_mode.load(),next_mode.load(),transfer_state.load());
    httpd_resp_set_type(req,"application/json");
    httpd_resp_set_hdr(req,"Cache-Control","no-store");
    return httpd_resp_send(req,json,HTTPD_RESP_USE_STRLEN);
}

static esp_err_t get_handler(httpd_req_t *req) {
    char uri[128];
    strlcpy(uri,req->uri,sizeof(uri));
    if (char *query=strchr(uri,'?')) *query=0;
    if (!strcmp(uri,"/status")) return status_handler(req);
    if (!strcmp(uri,"/NetWorkStatus")) return httpd_resp_send(req,current_mode ? "1":"0",1);
    const char *name=(!strcmp(uri,"/") || !strcmp(uri,"/index.html")) ? "index.html" : uri+1;
    struct Asset {const char *name,*type;};
    static const Asset assets[]={
        {"index.html","text/html; charset=utf-8"},{"script.min.js","application/javascript"},
        {"bootstrap.min.js","application/javascript"},{"bootstrap.min.css","text/css"},
        {"styles.min.css","text/css"},{"placeholder.svg","image/svg+xml"}
    };
    const char *type=nullptr;
    for (const auto &asset:assets) if (!strcmp(name,asset.name)) type=asset.type;
    if (!type) return httpd_resp_send_err(req,HTTPD_404_NOT_FOUND,"Resource not found");
    char path[160];
    snprintf(path,sizeof(path),"/sdcard/HTML/%s/%s",current_mode ? "STA":"AP",name);
    FILE *file=fopen(path,"rb");
    if (!file) return httpd_resp_send_err(req,HTTPD_404_NOT_FOUND,"Copy AP and STA folders into SD /HTML/");
    char *buffer=(char*)malloc(4096);
    if (!buffer) { fclose(file); return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"No memory"); }
    httpd_resp_set_type(req,type);
    httpd_resp_set_hdr(req,"Cache-Control","no-store");
    esp_err_t err=ESP_OK;
    size_t length;
    while ((length=fread(buffer,1,4096,file))!=0) {
        if ((err=httpd_resp_send_chunk(req,buffer,length))!=ESP_OK) break;
    }
    if (ferror(file)) err=ESP_FAIL;
    fclose(file); free(buffer);
    if (err==ESP_OK) err=httpd_resp_send_chunk(req,nullptr,0);
    return err;
}

static bool receive_exact(httpd_req_t *req,uint8_t *data,size_t length) {
    unsigned timeouts=0;
    while (length) {
        int got=httpd_req_recv(req,(char*)data,std::min(length,(size_t)4096));
        if (got==HTTPD_SOCK_ERR_TIMEOUT && ++timeouts<=3) continue;
        if (got<=0) return false;
        timeouts=0; data+=got; length-=got;
    }
    return true;
}

static esp_err_t upload_handler(httpd_req_t *req) {
    if (req->content_len!=NETWORK_PACKET_BYTES) {
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Expected 400x400 pixels: 80001 bytes including mode flag");
        return ESP_FAIL;
    }
    if (xSemaphoreTake(frame_gate,0)!=pdTRUE) {
        httpd_resp_set_status(req,"409 Conflict");
        httpd_resp_send(req,"Screen is busy; wait for the current refresh",HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }
    if (!network_power_begin_transfer()) {
        xSemaphoreGive(frame_gate);
        httpd_resp_set_status(req,"503 Service Unavailable");
        httpd_resp_send(req,"Device is powering off",HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }
    transfer_state=1;
    uint8_t flag=0;
    bool received=receive_exact(req,&flag,1) && receive_exact(req,frame_data,NETWORK_FRAME_BYTES);
    wifi_config_t config={};
    const char *error=nullptr;
    if (!received) error="Image transfer incomplete";
    else if (flag>1) error="Invalid mode flag; rotate the image in the web page";
    else if (!network_frame_valid(frame_data,NETWORK_FRAME_BYTES)) error="Invalid six-color pixel data";
    else if (flag==1 && !sta_config(&config)) error="Configure Wi-Fi in Xiaozhi mode before choosing STA";
    if (error) {
        transfer_state=4; network_power_end_transfer(); xSemaphoreGive(frame_gate);
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,error);
        return ESP_FAIL;
    }
    submitted_mode=flag;
    transfer_state=2;
    xEventGroupSetBits(server_groups,NETWORK_FRAME_READY);
    httpd_resp_set_status(req,"202 Accepted");
    return httpd_resp_send(req,"Image received; refreshing screen",HTTPD_RESP_USE_STRLEN);
}

esp_err_t network_frame_complete(void) {
    esp_err_t err=save_mode(submitted_mode);
    transfer_state=err==ESP_OK ? 3:4;
    network_power_end_transfer();
    xSemaphoreGive(frame_gate);
    return err;
}

void network_reset_to_ap(void) {
    ESP_ERROR_CHECK(save_mode(0));
    esp_restart();
}

esp_err_t network_server_start(uint8_t *frame) {
    if (!frame) return ESP_ERR_INVALID_ARG;
    frame_data=frame;
    server_groups=xEventGroupCreate();
    frame_gate=xSemaphoreCreateBinary();
    if (!server_groups || !frame_gate) return ESP_ERR_NO_MEM;
    xSemaphoreGive(frame_gate);
    nvs_handle_t nvs;
    if (nvs_open("PhotoPainter",NVS_READONLY,&nvs)==ESP_OK) {
        uint8_t saved=0;
        nvs_get_u8(nvs,"NetworkMode",&saved); nvs_close(nvs);
        next_mode=saved==1 ? 1:0;
    }
    next_mode=next_mode==1 ? 1:0;
    esp_err_t err=start_wifi();
    if (err!=ESP_OK) return err;
    httpd_config_t config=HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn=httpd_uri_match_wildcard;
    httpd_handle_t server=nullptr;
    if ((err=httpd_start(&server,&config))!=ESP_OK) return err;
    httpd_uri_t uri={}; uri.uri="/dataUP"; uri.method=HTTP_POST; uri.handler=upload_handler;
    if ((err=httpd_register_uri_handler(server,&uri))!=ESP_OK) return err;
    uri.uri="/*"; uri.method=HTTP_GET; uri.handler=get_handler;
    return httpd_register_uri_handler(server,&uri);
}
