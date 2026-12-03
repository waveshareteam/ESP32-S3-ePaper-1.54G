"""Exercise the firmware's album scheduler with simulated monotonic time."""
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
#include "album_playback_state.h"
#include <assert.h>
#include <stdio.h>
int main() {
    AlbumPlaybackState state;
    assert(state.Interval() == 300000 && !state.Enabled());
    assert(!state.Start(0, 0));
    assert(state.TakeNext(3, 900000) == -1); // Startup never autoplays.
    assert(state.Start(3, 100));
    assert(state.TakeNext(3, 300099) == -1);
    assert(state.TakeNext(3, 300100) == 0);
    assert(state.TakeNext(3, 900000) == -1); // Slow refresh cannot queue frames.
    assert(!state.Select(1, 3));
    state.Complete(900000);
    assert(state.TakeNext(3, 1199999) == -1);
    assert(state.TakeNext(3, 1200000) == 1);
    state.Complete(1200000);
    assert(state.TakeNext(3, 1500000) == 2);
    state.Complete(1500000);
    assert(state.TakeNext(3, 1800000) == 0); // All images, wrapping in scan order.
    state.Stop(); state.Complete(1800100);
    assert(state.TakeNext(3, 3000000) == -1);
    assert(!state.Select(-1, 3) && !state.Select(3, 3));
    assert(state.Select(1, 3));
    assert(!state.Enabled() && state.TakeNext(3, 3000000) == 1);
    state.Complete(3000050);
    assert(!state.SetInterval(0, 3, 0));
    assert(!state.SetInterval(864001, 3, 0));
    assert(!state.SetInterval(60, 0, 0));
    assert(state.SetInterval(60, 3, 3000100));
    assert(state.Enabled() && state.Interval() == 60000);
    assert(state.TakeNext(3, 3060099) == -1);
    assert(state.TakeNext(3, 3060100) == 2); // Continue after manually chosen image.
    state.Stop(); state.Complete(3060200);
    assert(state.TakeNext(3, 4000000) == -1);
    assert(state.SetInterval(240*3600, 3, 0));
    assert(state.Interval() == 864000000);
    AlbumPlaybackState wrap;
    assert(wrap.SetInterval(60, 1, UINT32_MAX-30000));
    assert(wrap.TakeNext(1, 29998) == -1);
    assert(wrap.TakeNext(1, 29999) == 0);
    wrap.Complete(30000);
    assert(wrap.TakeNext(1, 90000) == 0);
    puts("PASS: default five minutes, start/stop, all-image wrap, manual selection, busy refresh, completion-based timing, minute/hour limits and clock wrap");
}
'''
    with tempfile.TemporaryDirectory(prefix='playback-test-', dir=ROOT) as temporary:
        path = Path(temporary)
        cpp = path/'test.cpp'
        cpp.write_text(source)
        exe = path/'test.exe'
        subprocess.run([args.cxx, '-std=c++14', '-I'+str(ROOT/'components/user_app_bsp/mode_src'), str(cpp), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
