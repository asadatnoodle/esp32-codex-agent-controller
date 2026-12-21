import AppKit
import SwiftUI

private final class EyeTracker: ObservableObject {
    let pointer = newEyes()
    deinit { freeEyes(pointer) }
}

extension Color {
    init(dialRGB value: UInt32) {
        self.init(.sRGB,red:Double((value>>16)&255)/255,
                  green:Double((value>>8)&255)/255,blue:Double(value&255)/255)
    }
}

struct DialFace: View {
    @AppStorage("faceIndex") private var baseIndex = 0
    let phase: String
    var waiting = 0
    var size: CGFloat
    var mini = false
    @StateObject private var tracker = EyeTracker()
    @Environment(\.accessibilityReduceMotion) private var reduced
    private static let phases = ["idle","thinking","working","review","blocked","finished","stopped"]

    var body: some View {
        TimelineView(.animation(minimumInterval: mini ? 1/12 : 1/25, paused: reduced || (mini && !["working","thinking","review","blocked"].contains(phase)))) { tick in
            face(tick.date.timeIntervalSinceReferenceDate)
        }.frame(width:size,height:size).accessibilityHidden(true)
    }
    private func face(_ time: Double) -> some View {
        let index = Self.phases.firstIndex(of: waiting > 0 ? "review" : phase) ?? 0
        let gaze = look(tracker.pointer, UInt32(index), UInt32(truncatingIfNeeded:Int(time*1000)),
                        reduced ? 0:1, mini ? 1:0, Int32(clamping:waiting))
        let tint = Color(dialRGB:gaze.color)
        let width = max(mini ? 1:1.35,size/63)
        let core = Double(gaze.core)
        let energy = Double(gaze.energy)
        return ZStack {
            Circle().fill(Color(dialRGB:dialColor(UInt32(clamping:baseIndex))))
            Circle().strokeBorder(.white.opacity(core>0 ? 0:0.16),lineWidth:mini ? 0.55:0.85)
            Circle().strokeBorder(tint.opacity(energy*0.46),lineWidth:width*2.8)
                .blur(radius:width*1.25).clipShape(Circle())
            Circle().strokeBorder(tint.opacity(core),lineWidth:width)
            Canvas { context, bounds in
                let scale = bounds.width / 2.04
                for eye in [gaze.left,gaze.right] {
                    let w = CGFloat(eye.width)*scale, h = CGFloat(eye.height)*scale
                    let rect = CGRect(x:-w/2,y:-h/2,width:w,height:h)
                    let transform = CGAffineTransform(a:CGFloat(eye.a),b:CGFloat(eye.b),c:CGFloat(eye.c),d:CGFloat(eye.d),
                        tx:bounds.width/2+CGFloat(eye.x)*scale,ty:bounds.height/2+CGFloat(eye.y)*scale)
                    let shape = Path(roundedRect:rect,cornerRadius:min(w,h)/2).applying(transform)
                    context.fill(shape,with:.color(.white))
                }
            }
        }
    }
}

private struct NotchOutline: Shape {
    func path(in r: CGRect) -> Path {
        let w=r.width,h=r.height, lip:CGFloat=7, radius=min(23,h*0.32)
        var p=Path()
        p.move(to:.zero)
        p.addQuadCurve(to:CGPoint(x:lip,y:lip),control:CGPoint(x:lip,y:0))
        p.addLine(to:CGPoint(x:lip,y:h-radius))
        p.addQuadCurve(to:CGPoint(x:lip+radius,y:h),control:CGPoint(x:lip,y:h))
        p.addLine(to:CGPoint(x:w-lip-radius,y:h))
        p.addQuadCurve(to:CGPoint(x:w-lip,y:h-radius),control:CGPoint(x:w-lip,y:h))
        p.addLine(to:CGPoint(x:w-lip,y:lip))
        p.addQuadCurve(to:CGPoint(x:w,y:0),control:CGPoint(x:w-lip,y:0))
        p.closeSubpath()
        return p
    }
}

private struct NotchCap: View {
    @ObservedObject var model: Controller
    let width, bar: CGFloat
    let toggle: () -> Void

    var body: some View {
        Button(action:toggle) {
            HStack(spacing:0) {
                if !model.splitNotch { Spacer() }
                DialFace(phase:model.phase,waiting:model.waiting,size:bar*0.81).frame(width:42)
                if model.splitNotch { Spacer() }
                let running=Array(model.running.prefix(4))
                if running.count>1 {
                    Grid(horizontalSpacing:1.5,verticalSpacing:1.5) {
                        ForEach(0..<(running.count+1)/2,id:\.self) { row in
                            GridRow {
                                ForEach(running.dropFirst(row*2).prefix(2)) { chat in
                                    DialFace(phase:chat.eyes,waiting:chat.phase=="review" ? 1:0,
                                             size:running.count>2 ? bar*0.34 : bar*0.47,mini:true)
                                }
                            }
                        }
                    }.frame(width:model.splitNotch ? 42:36).padding(.trailing,model.splitNotch ? 0:5)
                }
            }.padding(.horizontal,7).frame(width:width,height:bar).contentShape(Rectangle())
        }.buttonStyle(.plain).accessibilityLabel("Toggle Agent Controller, \(model.active) active, \(model.waiting) waiting")
            .background(NotchOutline().fill(.black))
    }
}

private struct NotchControl: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        configuration.label.font(.system(size:12,weight:.medium))
            .foregroundStyle(.white.opacity(configuration.isPressed ? 1:0.78))
            .frame(width:26,height:26).background(Color(white:configuration.isPressed ? 0.23:0.11),in:Circle())
            .contentShape(Circle())
    }
}

private struct NotchView: View {
    @ObservedObject var model: Controller
    let toggle, show: () -> Void
    @State private var selected: String?
    @State private var page = 0
    private var chats: [Chat] { model.running.isEmpty ? Array(model.chats.prefix(4)) : model.running }
    private var pages: Int { max(1,(chats.count+3)/4) }
    private var visible: [Chat] { Array(chats.dropFirst(min(page,pages-1)*4).prefix(4)) }
    private var focus: Chat? { visible.first(where:{$0.id == selected}) ?? visible.first }

    var body: some View {
        VStack(spacing:0) {
            HStack(spacing:8) {
                Text(chats.count==1 ? chats[0].project : (model.running.isEmpty ? "Recent chats" : "Active chats"))
                    .font(.system(size:12,weight:.semibold)).lineLimit(1)
                Spacer()
                if pages>1 {
                    Button { page=(page+pages-1)%pages } label: { Image(systemName:"chevron.left") }.accessibilityLabel("Previous chats")
                    Text("\(min(page+1,pages)) / \(pages)").font(.caption).monospacedDigit()
                    Button { page=(page+1)%pages } label: { Image(systemName:"chevron.right") }.accessibilityLabel("Next chats")
                }
                Button(action:show) { Image(systemName:"slider.horizontal.3").frame(width:23,height:23) }
                    .help("Show Agent Controller").accessibilityLabel("Show Agent Controller")
                Button(action:toggle) { Image(systemName:"chevron.up").frame(width:23,height:23) }
                    .accessibilityLabel("Collapse notch")
            }.frame(height:37).padding(.leading,25).padding(.trailing,18)
                .buttonStyle(NotchControl())
            HStack(spacing:10) {
                if let chat=focus {
                    Button {
                        toggle()
                        model.openChat(chat)
                        if model.openError { show() }
                    } label: {
                        HStack(spacing:14) {
                            DialFace(phase:chat.eyes,waiting:chat.phase=="review" ? model.waiting:0,size:70)
                            VStack(alignment:.leading,spacing:5) {
                                HStack {
                                    Text(chat.status).font(.system(size:11,weight:.medium))
                                    Spacer()
                                    Image(systemName:"arrow.up.right").font(.caption2)
                                }.foregroundStyle(.white.opacity(0.76))
                                Text(chat.title).font(.system(size:14,weight:.semibold)).lineLimit(2)
                                Text(chat.activity).font(.system(size:12)).foregroundStyle(.white.opacity(0.75)).lineLimit(2)
                            }.multilineTextAlignment(.leading)
                        }.padding(.horizontal,16).frame(width:chats.count==1 ? 398:319,height:113).contentShape(Rectangle())
                            .background(Color(white:0.09),in:RoundedRectangle(cornerRadius:18,style:.continuous))
                    }.buttonStyle(.plain).help("Open \(chat.title) in Codex")
                    if chats.count>1 {
                        VStack(spacing:8) {
                            ForEach(0..<(visible.count+1)/2,id:\.self) { row in
                                HStack(spacing:6) {
                                    ForEach(visible.dropFirst(row*2).prefix(2)) { chat in
                                        choice(chat)
                                    }
                                }
                            }
                        }.frame(maxWidth:.infinity).frame(height:113)
                            .background(Color(white:0.09),in:RoundedRectangle(cornerRadius:18,style:.continuous))
                    }
                } else {
                    Button("Show Agent Controller",action:show).buttonStyle(.plain).padding(12).background(Color(white:0.16),in:Capsule())
                        .frame(maxWidth:.infinity)
                }
            }.frame(height:115).padding(.horizontal,15).padding(.bottom,10)
        }
        .frame(width:chats.count==1 ? 428:636,height:162,alignment:.top)
        .background(RoundedRectangle(cornerRadius:24,style:.continuous).fill(.black))
        .preferredColorScheme(.dark)
    }

    private func choice(_ chat: Chat) -> some View {
        let current=chat.id==focus?.id
        return Button { selected=chat.id } label: {
            HStack(spacing:8) {
                DialFace(phase:chat.eyes,waiting:chat.phase=="review" ? 1:0,size:24,mini:true)
                VStack(alignment:.leading,spacing:1) {
                    Text(chat.project).font(.system(size:12,weight:.medium))
                    if visible.filter({$0.project == chat.project}).count > 1 {
                        Text(chat.title).font(.system(size:10)).foregroundStyle(.white.opacity(0.8))
                    }
                }.lineLimit(1)
                Spacer(minLength:0)
            }.padding(.horizontal,11).frame(width:132,height:46).foregroundStyle(.white)
             .contentShape(Capsule())
             .background(Color(white:current ? 0.235:0.16),in:Capsule())
             .overlay(Capsule().strokeBorder(.white.opacity(current ? 0.46:0),lineWidth:1))
        }.buttonStyle(.plain)
            .accessibilityLabel("\(chat.project), \(chat.title), \(chat.status)")
            .accessibilityAddTraits(current ? .isSelected : [])
            .help(chat.title)
    }
}

private final class ChatPanel: NSPanel {
    override var canBecomeKey: Bool { true }
    override var canBecomeMain: Bool { false }
}

final class NotchPanel: NSPanel {
    private let model: Controller
    private let show: () -> Void
    private var detail: ChatPanel?
    private var outside: Any?
    private var local: Any?
    private var lastFrame = NSRect.zero
    private var center: CGFloat = 0
    init(model: Controller, show: @escaping () -> Void) {
        self.model=model;self.show=show
        super.init(contentRect:.zero,styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
        configure(self)
    }
    private func configure(_ p: NSPanel) {
        p.isOpaque=false; p.backgroundColor = .clear; p.hasShadow=false; p.hidesOnDeactivate=false
        p.isFloatingPanel=true; p.level = .statusBar + 1; p.isReleasedWhenClosed=false
        p.collectionBehavior=[.canJoinAllSpaces,.fullScreenAuxiliary,.stationary,.ignoresCycle]
        p.isMovable=false;p.animationBehavior = .none
        p.appearance=NSAppearance(named:.darkAqua)
    }
    private var detailFrame: NSRect {
        let w: CGFloat = (model.running.isEmpty ? model.chats.count : model.running.count)==1 ? 428:636
        return NSRect(x:round(center-w/2),y:frame.minY-162,width:w,height:162)
    }
    private func toggle(){
        if detail != nil { collapse();return }
        let rect=detailFrame
        let p=ChatPanel(contentRect:rect,styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
        configure(p)
        let view=NotchView(model:model,toggle:{[weak self] in self?.collapse()},show:show)
        let host=NSHostingView(rootView:view)
        host.sizingOptions=[]
        p.contentView=host
        p.setFrame(rect,display:true)
        detail=p
        p.makeKeyAndOrderFront(nil)
        if !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
            host.wantsLayer=true
            let reveal=CABasicAnimation(keyPath:"transform.translation.y")
            reveal.fromValue=14;reveal.toValue=0;reveal.duration=0.22
            reveal.timingFunction=CAMediaTimingFunction(name:.easeOut)
            host.layer?.add(reveal,forKey:"open")
            let fade=CABasicAnimation(keyPath:"opacity")
            fade.fromValue=0;fade.toValue=1;fade.duration=0.16
            host.layer?.add(fade,forKey:"fade")
        }
        outside=NSEvent.addGlobalMonitorForEvents(matching:[.leftMouseDown,.rightMouseDown]) { [weak self] _ in self?.collapse() }
        local=NSEvent.addLocalMonitorForEvents(matching:[.leftMouseDown,.rightMouseDown,.keyDown]) { [weak self] e in
            if e.type == .keyDown {
                if e.keyCode==53 { self?.collapse();return nil }
            } else if e.window !== self && e.window !== self?.detail { self?.collapse() }
            return e
        }
    }
    func collapse(){
        guard let detail else { return }
        if let outside { NSEvent.removeMonitor(outside);self.outside=nil }
        if let local { NSEvent.removeMonitor(local);self.local=nil }
        detail.orderOut(nil)
        self.detail=nil
    }
    func refresh(_ model: Controller){
        guard model.streaming && model.showNotch,
              let screen=NSScreen.screens.first(where:{$0.safeAreaInsets.top>0 && $0.auxiliaryTopLeftArea != nil && $0.auxiliaryTopRightArea != nil}),
              let left=screen.auxiliaryTopLeftArea, let right=screen.auxiliaryTopRightArea else {
            collapse()
            if isVisible { orderOut(nil) }
            return
        }
        center=(left.maxX+right.minX)/2
        let bar=screen.safeAreaInsets.top
        // Leave the app menu alone by default. Split mode uses both shoulders.
        let start=model.splitNotch ? left.maxX-49 : left.maxX-7
        let end=right.minX+(model.splitNotch ? (model.running.count<2 ? 7:49) : (model.running.count<2 ? 49:90))
        let rect=NSRect(x:round(start),y:screen.frame.maxY-bar,width:round(end-start),height:bar)
        if lastFrame != rect {
            if frame.minY != rect.minY || frame.minX != rect.minX { collapse() }
            let view=NotchCap(model:model,width:rect.width,bar:bar,toggle:{[weak self] in self?.toggle()})
            let host=NSHostingView(rootView:view.ignoresSafeArea())
            host.sizingOptions=[]
            contentView=host
            setFrame(rect,display:true)
            lastFrame=rect
        }
        if let detail,detail.frame != detailFrame { detail.setFrame(detailFrame,display:true) }
        if !isVisible { orderFrontRegardless() }
    }
}
