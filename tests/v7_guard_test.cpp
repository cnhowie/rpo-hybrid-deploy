// SPDX-License-Identifier: GPL-3.0
#include "utils/v7_guard.hpp"
#include <cassert>
#include <limits>

int main(int argc, char**) {
    v7::Watchdog wd;
    v7::Watchdog::Command c{};
    wd.receive(c,{.4f,0,0},10);
    assert(!wd.expire(c,10+wd.timeout_ns-1) && c[0]==.4f);
    assert(wd.expire(c,10+wd.timeout_ns) && !c[0]);
    wd.receive(c,{.4f,0,0},300000000);
    assert(!c[0] && wd.neutral_required);
    wd.receive(c,{},300000001);
    wd.receive(c,{.4f,0,0},300000002);
    assert(c[0]==.4f);
    wd.receive(c,{.4f,0,0},600000002); // gap between callbacks without inference
    assert(!c[0] && wd.neutral_required);
    wd.receive(c,{},600000003);
    wd.receive(c,{0,std::numeric_limits<float>::quiet_NaN(),0},600000004);
    assert(!c[1] && wd.neutral_required);

    float q=0, step=0;
    for (int i=0; i<500; ++i) {
        float prev=step;
        q=v7::limited(i<7 ? 1.f : -.2f,q,step,.005f);
        assert(std::abs(step-prev)<=.005001f);
    }
    assert(std::abs(q+.2f)<1e-5f && std::abs(step)<1e-5f);
    if (argc==1) return 0;

    v7::Recorder rec;
    rec.open_log(23);
    for (int k=0;k<1500;++k) {
        v7::Record r{};
        r.n=23;
        r.stamp=v7::now_ns();
        r.frame=k;
        rec.control(r);
        rec.inference(r);
    }
    rec.event("before abrupt exit");
    ::_exit(0); // bypass destructors and msync
}
