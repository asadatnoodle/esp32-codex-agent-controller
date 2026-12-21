#include "Eyes.h"
#include "../src/ring.h"

using namespace dial::eyes;
struct Tracker {
    Animator animator;
    dial::AttentionRing ring;
    unsigned previous = 0;
};
unsigned dialColor(unsigned index) {
    return dial::faceColors[index<dial::faceCount ? index:0];
}
void *newEyes() { return new Tracker; }
void freeEyes(void *eyes) { delete static_cast<Tracker *>(eyes); }

// Use the dial's animator and project the same capsules as eyes::paint.
// SwiftUI rasterizes at the screen's native scale, including the tiny roster.
Gaze look(void *eyes, unsigned phase, unsigned now, int motion, int miniature, int waiting) {
    auto &tracker = *static_cast<Tracker *>(eyes);
    auto &a = tracker.animator;
    unsigned delta = now - tracker.previous;
    a.advance(phase < Count ? Phase(phase) : Welcome, now, delta > 120 ? 0 : delta, motion && !miniature && tracker.previous);
    tracker.previous = now;
    auto p = a.current;
    if (miniature) {
        p.yaw *= .45f; p.pitch *= .5f; p.split *= 1.13f;
    }
    Vec forward{0,0},right{1,0},down{0,1};
    rotate(forward,right,p.yaw); rotate(down,forward,p.pitch); rotate(right,down,p.roll);
    Gaze result{};
    tracker.ring.advance(now,waiting,motion,a.phase);
    result.color=tracker.ring.color;
    result.core=tracker.ring.core;
    result.energy=tracker.ring.brightness/255.f;
    for (int i=0; i<2; ++i) {
        auto eye=p.eye[i];
        Vec n=forward,u=right,v=down;
        rotate(n,u,i?p.split:-p.split); rotate(u,v,eye.tilt);
        float lid=.06f+.94f*(a.lid<eye.open?a.lid:eye.open);
        float factor=miniature ? (phase==Review?1.08f:1.45f) : 1.f;
        (i?result.right:result.left)={n.x,n.y,u.x,u.y*lid,v.x,v.y*lid,eye.w*factor,eye.h*factor};
    }
    return result;
}
