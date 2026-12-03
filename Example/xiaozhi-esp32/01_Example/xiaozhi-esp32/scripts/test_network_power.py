"""Simulate real network power policy with a virtual clock, without waiting five minutes."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    source = r'''
#include "network_power_state.h"
#include <assert.h>
#include <stdio.h>
int main() {
    NetworkPowerState state;
    state.Reset(1000);
    assert(!state.ClaimShutdown(300999));assert(state.ClaimShutdown(301000)==2);
    assert(!state.BeginTransfer() && state.ShutdownPending(301000));
    state.Connected(true,301001);assert(!state.ShutdownPending(301001));
    state.RetryShutdown();assert(!state.ClaimShutdown(10000000));
    state.Connected(false,10000001);
    assert(!state.ClaimShutdown(10300000));
    state.Connected(true,10300000);assert(!state.ClaimShutdown(99999999));
    state.Connected(false,100000000);
    state.Connected(false,100100000); // Repeated disconnect notifications do not restart the clock.
    assert(state.ClaimShutdown(100300000)==2);
    state.Connected(true,100300001);state.Connected(false,100300002);
    assert(!state.ShutdownPending(100300003)); // Reconnect then disconnect during shutdown starts fresh.
    state.RetryShutdown();assert(!state.ClaimShutdown(100600001));
    assert(state.ClaimShutdown(100600002)==2);
    state.Reset(0);state.Connected(true,100);
    assert(state.BeginTransfer());state.Connected(false,1000);
    assert(!state.ClaimShutdown(900000)); // Do not cut power during upload/display.
    state.EndTransfer();assert(state.ClaimShutdown(900000)==2);
    state.Reset(0);assert(state.BeginTransfer());state.EndTransfer();
    assert(!state.ClaimShutdown(299999));assert(state.ClaimShutdown(300000)==2);
    state.Reset(0);state.Connected(true,100);
    assert(!state.ClaimShutdown(864000000)); // No operation is required while connected.
    state.Connected(false,864000001);assert(!state.ClaimShutdown(864300000));
    assert(state.ClaimShutdown(864300001)==2);
    const uint64_t far = 0x100000000ULL + 1000;
    state.Reset(far);assert(!state.ClaimShutdown(far+299999));
    assert(state.ClaimShutdown(far+300000)==2);
    puts("PASS: only unconnected/disconnected time counts; connected indefinitely, reconnect reset, repeated disconnect events, exact five-minute deadline, busy refresh deferral and reconnect during shutdown");

}
'''
    with tempfile.TemporaryDirectory(prefix='network-power-', dir=ROOT) as temporary:
        path = Path(temporary)
        cpp = path/'test.cpp'
        cpp.write_text(source)
        exe = path/'test.exe'
        subprocess.run([args.cxx, '-std=c++14', '-I'+str(ROOT/'components/http_server_bsp'), str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
