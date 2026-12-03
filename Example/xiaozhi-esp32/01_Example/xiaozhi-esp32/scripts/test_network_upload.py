"""Compile the actual receive/upload handlers against host HTTP/RTOS stubs."""
from pathlib import Path
import argparse
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--cxx',default='g++')
    args=parser.parse_args()
    source=(ROOT/'components/http_server_bsp/server_bsp.cpp').read_text()
    handlers=source[source.index('static bool receive_exact'):source.index('esp_err_t network_frame_complete')]
    harness=r'''
#include <algorithm>
#include <assert.h>
#include <string.h>
#include <string>
#include <vector>
#include <stdio.h>
#include "network_frame.h"
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define HTTPD_SOCK_ERR_TIMEOUT -3
#define HTTPD_400_BAD_REQUEST 400
#define HTTPD_RESP_USE_STRLEN -1
#define NETWORK_FRAME_READY 1
#define pdTRUE 1
struct httpd_req_t { size_t content_len; std::vector<uint8_t> body; size_t offset=0; int timeouts=0; int status=200; std::string response; };
struct wifi_config_t {};
static bool available=true,saved_sta=true;
static bool power_closing=false,power_busy=false;
static bool network_power_begin_transfer(){if(power_closing)return false;power_busy=true;return true;}
static void network_power_end_transfer(){power_busy=false;}
static int frame_gate=0,server_groups=0,transfer_state=0,ready=0;
static uint8_t submitted_mode=0,buffer[NETWORK_FRAME_BYTES];
static uint8_t *frame_data=buffer;
static bool sta_config(wifi_config_t*) { return saved_sta; }
static int xSemaphoreTake(int,int) { if(!available) return 0;available=false;return 1; }
static void xSemaphoreGive(int) { available=true; }
static void xEventGroupSetBits(int,int bit) { ready|=bit; }
static int httpd_req_recv(httpd_req_t *req,char *out,size_t size) {
    if(req->timeouts>0) {--req->timeouts;return HTTPD_SOCK_ERR_TIMEOUT;}
    size=std::min({size,(size_t)137,req->body.size()-req->offset});
    if(!size) return 0;
    memcpy(out,req->body.data()+req->offset,size);req->offset+=size;return size;
}
static int httpd_resp_send_err(httpd_req_t *req,int status,const char *text) {req->status=status;req->response=text;return 0;}
static void httpd_resp_set_status(httpd_req_t *req,const char *status) {req->status=atoi(status);}
static int httpd_resp_send(httpd_req_t *req,const char *text,int) {req->response=text;return 0;}
'''+handlers+r'''
static httpd_req_t request() {
    available=true;saved_sta=true;ready=0;transfer_state=0;power_closing=power_busy=false;
    return {NETWORK_PACKET_BYTES,std::vector<uint8_t>(NETWORK_PACKET_BYTES,0x11)};
}
int main() {
    auto closing=request();power_closing=true;
    assert(upload_handler(&closing)!=0 && closing.status==503 && available && !ready);
    auto req=request();req.body[0]=0;
    assert(upload_handler(&req)==0 && req.status==202 && !available && ready==1 && submitted_mode==0);
    assert(network_frame_valid(buffer,sizeof(buffer)) && power_busy);
    req=request();req.body[0]=1;
    assert(upload_handler(&req)==0 && req.status==202 && submitted_mode==1);
    req=request();req.body[0]=1;saved_sta=false;
    assert(upload_handler(&req)!=0 && req.status==400 && available && !ready);
    req=request();req.body[0]=0;req.content_len--;
    assert(upload_handler(&req)!=0 && req.status==400 && available && req.offset==0);
    req=request();req.body[0]=0;req.content_len++;
    assert(upload_handler(&req)!=0 && req.status==400 && available && req.offset==0);
    req=request();req.body[0]=0x10;
    assert(upload_handler(&req)!=0 && req.status==400 && available && !ready);
    for(unsigned code: {4,7,15}) {
        req=request();req.body[0]=0;req.body[500]=(code<<4)|1;
        assert(upload_handler(&req)!=0 && req.status==400 && available && !ready);
    }
    req=request();req.body[0]=0;req.body.resize(20);
    assert(upload_handler(&req)!=0 && req.status==400 && available && !ready);
    req=request();req.body[0]=0;req.timeouts=4;
    assert(upload_handler(&req)!=0 && req.status==400 && available && !ready);
    req=request();req.body[0]=0;req.timeouts=2;
    assert(upload_handler(&req)==0 && req.status==202 && !available && ready);
    req=request();req.body[0]=0;available=false;
    assert(upload_handler(&req)!=0 && req.status==409 && !available && !ready && req.offset==0);
    assert(!network_frame_valid(nullptr,NETWORK_FRAME_BYTES));
    assert(!network_frame_valid(buffer,NETWORK_FRAME_BYTES-1));
    puts("PASS: real upload handlers: AP/STA, fragmented reads, timeouts, short/oversized data, illegal flags/colors, busy buffer and credential checks");
}
'''
    with tempfile.TemporaryDirectory(prefix='network-test-',dir=ROOT) as temporary:
        folder=Path(temporary)
        cpp=folder/'upload.cpp';cpp.write_text(harness)
        exe=folder/'upload.exe'
        subprocess.run([args.cxx,'-std=c++14','-I'+str(ROOT/'components/http_server_bsp'),str(cpp),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True)

if __name__=='__main__': main()
