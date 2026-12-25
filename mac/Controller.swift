import SwiftUI
import AppKit
import ServiceManagement

private struct Event: Decodable {
    let event: String
    var number, text, state, identity, phase, path: String?
    var active, waiting, count, percent, base: Int?
    var multiple: Bool?
    var chats: [Chat]?
}

struct Chat: Decodable, Identifiable, Equatable {
    let id, project, title, phase, activity: String
    var running: Bool { ["working","thinking","review","blocked"].contains(phase) }
    var status: String {
        switch phase {
        case "working": return "Working"
        case "thinking": return "Thinking"
        case "review": return "Needs you"
        case "blocked", "failed": return "Blocked"
        case "finished": return "Finished"
        case "stopped": return "Stopped"
        default: return "Idle"
        }
    }
    var eyes: String { phase == "failed" ? "blocked" : phase }
}

final class Controller: ObservableObject {
    enum Screen { case searching, detected, progress, checked, ready, live, retry, error, restored }
    @Published var screen = Screen.searching
    @Published var message = "Plug the dial into your Mac with a USB data cable."
    @Published var number = ""
    @Published var identity = ""
    @Published var firmware = ""
    @Published var phase = "idle"
    @Published var active = 0
    @Published var waiting = 0
    @Published var chats = [Chat]()
    static let baseNames = ["Black","Graphite","Midnight","Plum","Pine","Merlot"]
    @Published var baseIndex = min(Controller.baseNames.count-1,max(0,UserDefaults.standard.integer(forKey:"faceIndex"))) {
        didSet {
            UserDefaults.standard.set(baseIndex,forKey:"faceIndex")
            sendColor()
        }
    }
    @Published var appliedBase: Int?
    private var colorPipe: Pipe?
    private func sendColor() {
        guard Self.baseNames.indices.contains(baseIndex) else { return }
        try? colorPipe?.fileHandleForWriting.write(contentsOf:Data([UInt8(baseIndex)]))
    }
    private let awake = Awake()
    @Published private(set) var keepingAwake = false
    @Published var keepAwake = (UserDefaults.standard.object(forKey:"keepAwake") as? Bool) ?? true {
        didSet {
            UserDefaults.standard.set(keepAwake, forKey:"keepAwake")
            updatePower()
            stateChanged?()
        }
    }
    private func updatePower() {
        let held = awake.update(enabled:keepAwake, connected:screen == .live, phases:chats.map(\.phase))
        if held != keepingAwake { keepingAwake = held }
    }
    @Published var openError = false
    var running: [Chat] { chats.filter { $0.running } }
    func openChat(_ chat: Chat) {
        guard streaming, chats.contains(where: { $0.id == chat.id }),
              let id = UUID(uuidString: chat.id), id.uuidString.lowercased() == chat.id,
              let url = URL(string:"codex://threads/" + chat.id), NSWorkspace.shared.open(url)
        else { openError = true; return }
    }
    @Published var percent = 0
    @Published var folder = UserDefaults.standard.string(forKey: "folder") ?? ""
    @Published var login = SMAppService.mainApp.status == .enabled
    @Published var loginNotice = ""
    @Published var busy = false
    @Published var backup = UserDefaults.standard.string(forKey: "backup") ?? ""
    @Published var showNotch = (UserDefaults.standard.object(forKey:"showNotch") as? Bool) ?? true {
        didSet { UserDefaults.standard.set(showNotch, forKey:"showNotch"); stateChanged?() }
    }
    @Published var splitNotch = UserDefaults.standard.bool(forKey:"splitNotch") {
        didSet { UserDefaults.standard.set(splitNotch,forKey:"splitNotch");stateChanged?() }
    }
    var hideWindow: (() -> Void)?
    var stateChanged: (() -> Void)?
    private var worker: Process?
    private var generation = 0
    private var activity: NSObjectProtocol?
    private var paired: String {
        get { UserDefaults.standard.string(forKey: "paired") ?? "" }
        set { UserDefaults.standard.set(newValue, forKey: "paired") }
    }
    var streaming: Bool { screen == .live || screen == .retry }
    var menuStatus: String {
        if screen == .live { return "\(active) active · \(waiting) waiting" }
        if screen == .retry { return "Reconnecting to dial…" }
        return busy ? "Firmware in progress" : "Open setup"
    }
    func start(){
        if paired.isEmpty { discover() }
        else { number = paired; run("live") }
    }
    func discover(){
        guard !busy else { return }
        number = ""; identity = ""; firmware = ""
        screen = .searching; message = "Plug the dial into your Mac with a USB data cable."
        run("discover")
    }
    func disconnect(){
        guard !busy else { return }
        paired = ""; discover()
    }
    func folderChanged(_ path: String){
        folder = path
        UserDefaults.standard.set(path, forKey: "folder")
        if streaming { run("live") }
    }
    func setLogin(_ yes: Bool){
        do {
            if yes { try SMAppService.mainApp.register() }
            else { try SMAppService.mainApp.unregister() }
            loginNotice = SMAppService.mainApp.status == .requiresApproval ? "Allow Agent Controller in Login Items." : ""
        } catch { loginNotice = "Move the app to Applications and check Login Items." }
        login = SMAppService.mainApp.status == .enabled
    }
    func stop(){
        awake.release()
        keepingAwake = false
        colorPipe = nil; appliedBase = nil
        generation += 1
        if let p = worker, p.isRunning {
            p.terminate()
            p.waitUntilExit()
        }
        worker = nil
    }
    private func finish(){
        if let activity { ProcessInfo.processInfo.endActivity(activity) }
        activity = nil; busy = false
    }
    private func fail(_ text: String){
        finish(); message = text; screen = .error; updatePower(); stateChanged?()
    }
    func run(_ action: String){
        guard !busy else { return }
        stop()
        chats = []; active = 0; waiting = 0; phase = "idle"
        let token = generation
        var args = [action]
        if action != "discover" { args.append(number) }
        if ["install","update","resume","factory"].contains(action) {
            args.append(identity)
            busy = true
            activity = ProcessInfo.processInfo.beginActivity(options:[.idleSystemSleepDisabled,.suddenTerminationDisabled],reason:"Verifying USB firmware")
        }
        if action == "live" {
            if !folder.isEmpty { args.append(folder) }
            screen = .retry; message = "Connecting to Codex and your dial…"
        } else if action != "discover" {
            screen = .progress; message = action == "connect" ? "Looking for the dial…" : "Checking your board…"; percent = 0
        }
        stateChanged?()
        let task = Process(), pipe = Pipe()
        task.executableURL = Bundle.main.bundleURL.appendingPathComponent("Contents/Resources/DialService/DialService")
        task.arguments = args
        task.standardOutput = pipe
        task.standardInput = FileHandle.nullDevice
        task.standardError = FileHandle.nullDevice
        task.environment = ProcessInfo.processInfo.environment.filter {
            ["HOME","PATH","LANG","TMPDIR","CODEX_HOME","USER","LOGNAME"].contains($0.key)
        }
        if action == "live" {
            let input = Pipe()
            _ = fcntl(input.fileHandleForWriting.fileDescriptor, F_SETNOSIGPIPE, 1)
            task.standardInput = input
            colorPipe = input
            task.environment?["DIAL_PALETTE_PIPE"] = "1"
            sendColor()
        }
        do { try task.run() } catch { fail("The bundled USB service could not start. Reinstall the app."); return }
        worker = task
        DispatchQueue.global(qos:.userInitiated).async { [weak self] in
            var buf = Data()
            let reader = pipe.fileHandleForReading
            while true {
                let chunk = reader.availableData
                if chunk.isEmpty { break }
                buf.append(chunk)
                while let i = buf.firstIndex(of: 10) {
                    let bytes = Data(buf[..<i])
                    buf.removeSubrange(...i)
                    guard let event = try? JSONDecoder().decode(Event.self, from: bytes) else { continue }
                    DispatchQueue.main.async { [weak self] in
                        guard let self, self.generation == token else { return }
                        self.consume(event)
                    }
                }
            }
            task.waitUntilExit()
            DispatchQueue.main.async { [weak self] in
                guard let self, self.generation == token else { return }
                self.worker = nil
                if self.screen == .progress || self.screen == .searching || self.streaming {
                    self.fail("The USB service stopped. Check the cable and try again.")
                }
            }
        }
    }
    private func consume(_ e: Event){
        switch e.event {
        case "found": number = e.number ?? ""; screen = .detected
        case "waiting": message = e.multiple == true ? "Connect just one Waveshare dial to get started." : "Plug the dial into your Mac with a USB data cable."
        case "progress": message = e.text ?? ""; percent = e.percent ?? 0
        case "backup": backup = e.path ?? ""; UserDefaults.standard.set(backup,forKey:"backup")
        case "checked":
            firmware = e.state ?? ""; identity = e.identity ?? ""; screen = .checked
        case "restored": finish(); paired = ""; screen = .restored
        case "ready": finish(); screen = .ready
        case "retry","live":
            if e.event == "live" { if paired != number { paired = number }; screen = .live }
            else { screen = .retry; message = "Codex is still connected on this Mac. The dial will reconnect automatically over USB." }
            phase = e.phase ?? "idle"; active = e.active ?? 0; waiting = e.waiting ?? 0
            appliedBase = e.base
            chats = e.chats ?? []
            updatePower()
        case "error": fail(e.text ?? "Check the USB connection.")
        default: break
        }
        stateChanged?()
    }
}

final class Delegate: NSObject, NSApplicationDelegate, NSWindowDelegate {
    let model = Controller()
    var window: NSWindow!
    var item: NSStatusItem!
    var notch: NotchPanel!
    func applicationDidFinishLaunching(_ notification: Notification){
        item = NSStatusBar.system.statusItem(withLength:NSStatusItem.variableLength)
        item.button?.image = NSImage(systemSymbolName:"eyes",accessibilityDescription:"Agent Controller") ?? NSImage(systemSymbolName:"circle.circle",accessibilityDescription:"Agent Controller")
        let size = NSSize(width:472,height:610)
        window = NSWindow(contentRect:NSRect(origin:.zero,size:size),styleMask:[.titled,.closable,.miniaturizable,.fullSizeContentView],backing:.buffered,defer:false)
        window.isReleasedWhenClosed=false;window.title="Agent Controller";window.delegate=self
        window.titleVisibility = .hidden
        window.titlebarAppearsTransparent = true
        window.isMovableByWindowBackground = true
        window.backgroundColor = .clear
        window.isOpaque = false
        window.appearance = NSAppearance(named:.darkAqua)
        // AppKit owns the outer bounds. The custom header already spans the
        // title bar, so the host must not add a second title-bar inset.
        let host = NSHostingView(rootView:Setup(app:model))
        host.safeAreaRegions = []
        host.sizingOptions = []
        window.contentView = host
        window.setContentSize(size)
        window.center()
        notch = NotchPanel(model:model){ [weak self] in self?.show() }
        model.hideWindow = { [weak self] in self?.window.orderOut(nil) }
        NotificationCenter.default.addObserver(self,selector:#selector(displayChange),name:NSApplication.didChangeScreenParametersNotification,object:nil)
        model.stateChanged = { [weak self] in self?.menu() }
        model.start();menu();show()
    }
    @objc func displayChange(){ notch.refresh(model) }
    @objc func toggleNotch(){ model.showNotch.toggle() }
    func menu(){
        notch.refresh(model)
        let menu=NSMenu()
        menu.addItem(withTitle:model.menuStatus,action:nil,keyEquivalent:"")
        if model.keepingAwake { menu.addItem(withTitle:"Keeping Mac awake",action:nil,keyEquivalent:"") }
        menu.addItem(.separator())
        menu.addItem(withTitle:"Show Agent Controller",action:#selector(show),keyEquivalent:"").target=self
        if model.streaming && NSScreen.screens.contains(where:{$0.safeAreaInsets.top>0}) {
            menu.addItem(withTitle:model.showNotch ? "Hide notch eyes" : "Show notch eyes",action:#selector(toggleNotch),keyEquivalent:"").target=self
        }
        if model.streaming { menu.addItem(withTitle:"Disconnect",action:#selector(disconnect),keyEquivalent:"").target=self }
        if !model.busy { menu.addItem(withTitle:"Quit",action:#selector(quit),keyEquivalent:"q").target=self }
        item.menu=menu
    }
    @objc func show(){
        notch?.collapse()
        NSApp.activate()
        window.makeKeyAndOrderFront(nil)
    }
    @objc func disconnect(){model.disconnect();show()}
    @objc func quit(){NSApp.terminate(nil)}
    func windowShouldClose(_ sender:NSWindow)->Bool { !model.busy }
    func applicationShouldTerminate(_ sender:NSApplication)->NSApplication.TerminateReply {
        if model.busy { show();return .terminateCancel }
        model.stop();return .terminateNow
    }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender:NSApplication)->Bool { false }
    func applicationShouldHandleReopen(_ sender:NSApplication,hasVisibleWindows flag:Bool)->Bool { show();return true }
}

@main struct Entry {
    static func main(){
        let app=NSApplication.shared, delegate=Delegate()
        app.delegate=delegate
        withExtendedLifetime(delegate){app.run()}
    }
}
