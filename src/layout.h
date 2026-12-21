#pragma once

namespace dial {
namespace layout {
// Display coordinates are pixels. Keep painted controls inside radius 108.
// Hit slop can extend into the margin, but never onto the scroll indicator.
constexpr int center=120, safeRadius=108, touchRadius=113;
struct Frame {
  int x,y,w,h;
  // Pixel centers, doubled to avoid rounding at the ends of a capsule.
  bool contains(int px,int py,int growX,int growY) const {
    const int radius=h+2*growY;
    int dx=2*(px-x)+1, dy=2*(py-y)+1;
    dx=(dx<0?-dx:dx)-(w+2*growX-radius);
    if(dx<0)dx=0;
    return dx*dx+dy*dy<=radius*radius;
  }
};
constexpr Frame back={69,47,36,36}, options={171,47,36,36};
constexpr Frame project={142,47,94,36}, mac={120,43,118,36};
constexpr Frame featured={120,123,208,56}, inbox={77,179,78,44}, agents={163,179,78,44};
constexpr Frame rows[]={{120,93,202,44},{120,143,204,44},{120,193,130,44}};
constexpr Frame choices[]={{120,93,184,44},{120,143,184,44},{120,193,130,44}};
constexpr Frame open={120,186,144,44};
constexpr Frame count={171,47,36,36}, primary={120,158,164,40},
                more={120,201,104,36}, proceed={120,182,132,42};
constexpr Frame action={120,162,178,48}, home={120,207,90,30};
// Grow downwards so the return target stays clear of the primary action.
constexpr Frame homeTouch={home.x,home.y+4,home.w+18,44};
}
}
