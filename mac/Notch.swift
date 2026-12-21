import AppKit
import SwiftUI

// The glass does not draw inside the camera housing. Join a small rounded
// extension to its bottom edge, keeping the entire menu bar unobstructed.
struct NotchOutline: Shape {
    func path(in r: CGRect) -> Path {
        let w = r.width, h = r.height
        var p = Path()
        p.move(to: .zero)
        p.addCurve(to: CGPoint(x:10,y:10),control1:CGPoint(x:7,y:0),control2:CGPoint(x:9,y:4))
        p.addCurve(to: CGPoint(x:28,y:h),control1:CGPoint(x:12,y:h-4),control2:CGPoint(x:17,y:h))
        p.addLine(to:CGPoint(x:w-28,y:h))
        p.addCurve(to:CGPoint(x:w-10,y:10),control1:CGPoint(x:w-17,y:h),control2:CGPoint(x:w-12,y:h-4))
        p.addCurve(to:CGPoint(x:w,y:0),control1:CGPoint(x:w-9,y:4),control2:CGPoint(x:w-7,y:0))
        return p
    }
}

struct AgentEyes: View {
    let phase: String
    let time: Double
    let reduced: Bool
    var body: some View {
        let review = phase=="review", curious = phase=="thinking", focused = phase=="working"
        let happy = phase=="finished", rest = phase=="stopped", concern = phase=="blocked"
        let still = reduced || review || rest || concern
        let b = time.truncatingRemainder(dividingBy:4.6)
        let blink = still ? 1.0 : max(0.09,min(1,abs(b-0.09)/0.09))
        let drift = still ? 0.0 : sin(time*1.3)*0.85 + sin(time*0.6)*0.45
        HStack(spacing:review ? 6:10) {
            ForEach(0..<2) { i in
                let narrow = concern && i==1
                let width: Double = review ? 13 : (happy || narrow ? 9 : (curious && i==0 ? 7.5 : 6.4))
                let height: Double = review ? 13 : (rest || happy || narrow ? 5 : (curious && i==1 ? 11 : 13))
                let angle: Double = happy ? (i==0 ? 14 : -14) : (concern ? (i==0 ? -18 : 14) : (curious ? -8 : 0))
                Capsule().fill(.white)
                    .frame(width:width,height:height*blink)
                    .rotationEffect(.degrees(angle))
            }
        }
        .rotationEffect(.degrees(curious ? -15 : (focused ? -13 : (concern ? 8 : 0))))
        .offset(x:drift + (focused ? 6 : (curious ? 3 : (concern ? -2 : 0))), y:focused ? -2 : (rest ? 2 : 0))
    }
}

func amberLevel(_ waiting: Int, _ time: Double, _ reduced: Bool) -> Double {
    let peak = [0.0,0.56,0.78,1.0][min(3,max(0,waiting))]
    return peak * (reduced ? 1 : 0.68 - 0.32 * cos(time * 2 * Double.pi / 3.8))
}

struct NotchFace: View {
    @ObservedObject var model: Controller
    @Environment(\.accessibilityReduceMotion) var reduced
    var show: () -> Void
    var body: some View {
        Button(action:show) {
            TimelineView(.animation(minimumInterval:1/30,paused:reduced)) { tick in
                let t = tick.date.timeIntervalSinceReferenceDate
                let outline = NotchOutline()
                ZStack {
                    outline.fill(.black)
                    outline.stroke(Color(red:1,green:0.555,blue:0.10),lineWidth:3)
                        .opacity(amberLevel(model.waiting,t,reduced))
                        .animation(reduced ? nil : .easeOut(duration:model.waiting == 0 ? 0.55 : 0.08), value:model.waiting)
                    AgentEyes(phase:model.phase,time:t,reduced:reduced)
                }.clipShape(outline).contentShape(outline)
            }
        }.buttonStyle(.plain).focusable(false)
         .accessibilityLabel("Agent Controller, "+model.phase+", \(model.waiting) waiting")
    }
}

final class NotchPanel: NSPanel {
    override var canBecomeKey: Bool { false }
    override var canBecomeMain: Bool { false }
    init(model: Controller, show: @escaping () -> Void) {
        super.init(contentRect:.zero,styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
        isOpaque=false; backgroundColor = .clear; hasShadow=false; hidesOnDeactivate=false
        isFloatingPanel=true; level = .statusBar; isReleasedWhenClosed=false
        collectionBehavior=[.canJoinAllSpaces,.fullScreenAuxiliary,.stationary,.ignoresCycle]
        contentView=NSHostingView(rootView:NotchFace(model:model,show:show))
        isMovable=false;animationBehavior = .none
    }
    func refresh(_ model: Controller){
        guard model.streaming && model.showNotch,
              let screen=NSScreen.screens.first(where:{$0.safeAreaInsets.top > 0 && $0.auxiliaryTopLeftArea != nil && $0.auxiliaryTopRightArea != nil}),
              let left=screen.auxiliaryTopLeftArea, let right=screen.auxiliaryTopRightArea else {
            if isVisible { orderOut(nil) }
            return
        }
        let center=(left.maxX+right.minX)/2
        let bottom=screen.frame.maxY-screen.safeAreaInsets.top
        let rect=NSRect(x:round(center)-44,y:bottom-26,width:88,height:27)
        if frame != rect { setFrame(rect,display:true) }
        if !isVisible { orderFrontRegardless() }
    }
}
