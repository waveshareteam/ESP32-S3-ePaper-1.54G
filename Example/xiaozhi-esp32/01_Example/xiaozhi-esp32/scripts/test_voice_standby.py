"""Exercise actual explicit-standby logic; GPIO21 events must not close sessions."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def function(source, signature):
    start = source.index(signature)
    opening = source.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    actual = function((ROOT/'main/application.cc').read_text(), 'void Application::RequestStandby(')
    power = function((ROOT/'components/button_bsp/button_bsp.c').read_text(), 'static void power_click(')
    harness = r'''
#include <assert.h>
#include <functional>
#include <vector>
#include <string>
#include <stdio.h>
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define set_bit_button(x) (1U<<(x))
static int pwr_groups=1, power_events;
static void xEventGroupSetBits(int group,unsigned bit){assert(group==1 && bit==1);++power_events;}
static std::vector<std::string> calls;
enum DeviceState {kDeviceStateIdle,kDeviceStateListening,kDeviceStateSpeaking};
enum {kAbortReasonNone};
struct Protocol {
    bool opened=true;
    bool IsAudioChannelOpened(){return opened;}
    void CloseAudioChannel(){calls.push_back("close");opened=false;}
};
struct Audio {
    void ResetDecoder(){calls.push_back("reset");}
};
class Application {
public:
    Protocol *protocol_;
    Audio audio_service_;
    DeviceState device_state_;
    std::vector<std::function<void()>> pending;
    void Schedule(std::function<void()> fn){pending.push_back(fn);}
    void AbortSpeaking(int){calls.push_back("abort");}
    void SetDeviceState(DeviceState state){device_state_=state;calls.push_back("idle");}
    void Flush(){auto work=std::move(pending);for(auto &fn:work)fn();}
    void RequestStandby();
};
''' + actual + power + r'''
int main(){
    Protocol protocol;Application app;app.protocol_=&protocol;
    for(auto state: {kDeviceStateListening,kDeviceStateSpeaking}) {
        calls.clear();protocol.opened=true;app.device_state_=state;
        for(int i=0;i<100;++i)power_click(nullptr,nullptr);
        app.Flush();assert(protocol.opened && calls.empty() && app.device_state_==state);
        app.RequestStandby();assert(calls.empty() && protocol.opened); // Runs in main loop.
        app.Flush();assert(!protocol.opened && app.device_state_==kDeviceStateIdle);
        std::vector<std::string> expected={"idle","reset","close"};
        if(state==kDeviceStateSpeaking)expected.insert(expected.begin(),"abort");
        assert(calls==expected);
        calls.clear();app.RequestStandby();app.Flush();assert(calls.empty());
    }
    calls.clear();app.protocol_=nullptr;app.RequestStandby();app.Flush();assert(calls.empty());
    assert(power_events==200);
    puts("PASS: GPIO21 events leave listening/speaking sessions active; explicit standby is scheduled, aborts once if needed, clears audio and closes once; repeated/uninitialized requests are safe");
}
'''
    with tempfile.TemporaryDirectory(prefix='standby-test-', dir=ROOT) as temporary:
        path = Path(temporary)
        cpp = path/'test.cpp'
        cpp.write_text(harness)
        exe = path/'test.exe'
        subprocess.run([args.cxx, '-std=c++14', str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
    album = (ROOT/'components/user_app_bsp/mode_src/xiaozhi_mode.cpp').read_text()
    assert 'pwr_groups' not in album and 'pwr_sleep_user_Task' not in album
    assert 'sleep_buff' not in album and 'pdMS_TO_TICKS(500)' not in album
    assert 'RequestStandby()' in function(album, 'void User_xiaozhi_stop_chat(')
    print('PASS: Xiaozhi no longer consumes physical power-key events or uses delayed double-toggle standby')


if __name__ == '__main__':
    main()
