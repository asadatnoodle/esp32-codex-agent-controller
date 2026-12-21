import SwiftUI
import AppKit
import ServiceManagement

private struct Event: Decodable {
    let event: String
    var number, text, state, identity, phase, path: String?
    var active, waiting, count, percent: Int?
    var multiple: Bool?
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
    @Published var count = 0
    @Published var percent = 0
    @Published var folder = UserDefaults.standard.string(forKey: "folder") ?? ""
    @Published var login = SMAppService.mainApp.status == .enabled
    @Published var loginNotice = ""
    @Published var busy = false
    @Published var backup = UserDefaults.standard.string(forKey: "backup") ?? ""
    @Published var showNotch = (UserDefaults.standard.object(forKey:"showNotch") as? Bool) ?? true {
        didSet { UserDefaults.standard.set(showNotch, forKey:"showNotch"); stateChanged?() }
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
        finish(); message = text; screen = .error; stateChanged?()
    }
    func run(_ action: String){
        guard !busy else { return }
        stop()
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
            if e.event == "live" { paired = number; screen = .live }
            else { screen = .retry; message = "Codex is still connected on this Mac. The dial will reconnect automatically over USB." }
            phase = e.phase ?? "idle"; active = e.active ?? 0; waiting = e.waiting ?? 0
            count = e.count ?? 0
        case "error": fail(e.text ?? "Check the USB connection.")
        default: break
        }
        stateChanged?()
    }
}

struct DialFace: View {
    var state: String
    var waiting: Int
    @Environment(\.accessibilityReduceMotion) var reduce
    var body: some View {
        TimelineView(.animation(minimumInterval: 1/25, paused: reduce)) { tick in
            let t = tick.date.timeIntervalSinceReferenceDate
            ZStack {
                Circle().fill(AngularGradient(colors:[.gray,.white,.gray,.white,.gray],center:.center))
                Circle().fill(Color(white:0.06)).padding(4)
                Circle().fill(.black).padding(8)
                Circle().stroke(Color(red:1,green:0.555,blue:0.10),lineWidth:2.6)
                    .opacity(amberLevel(waiting,t,reduce)).padding(10)
                AgentEyes(phase:state,time:t,reduced:reduce).scaleEffect(2.1)
            }
        }.frame(width:132,height:132).shadow(color:.black.opacity(0.16),radius:12,y:8)
        .accessibilityHidden(true)
    }
}

struct Setup: View {
    @ObservedObject var app: Controller
    @State private var confirmation = ""
    @State private var asking = false
    private func title(_ text: String) -> some View {
        Text(text).font(.system(size:25,weight:.semibold,design:.rounded))
    }
    private func note(_ text: String) -> some View {
        Text(text).foregroundStyle(.secondary).multilineTextAlignment(.center).lineSpacing(3).fixedSize(horizontal:false,vertical:true).frame(maxWidth:370)
    }
    private func primary(_ text: String, _ action: @escaping ()->Void) -> some View {
        Button(action:action) { Text(text).frame(minWidth:175) }.buttonStyle(.borderedProminent).controlSize(.large)
    }
    private var actionName: String {
        switch confirmation {
        case "factory": return "Switch to factory demo"
        case "update": return "Update firmware"
        case "resume": return "Reinstall dial"
        default: return "Install firmware"
        }
    }
    var body: some View {
        VStack(spacing:15) {
            HStack {
                Label("Agent Controller",systemImage:"circle.circle").fontWeight(.medium)
                Spacer()
                Text(app.number.isEmpty ? "USB" : "USB  ·  "+String(app.number.suffix(6))).font(.caption).foregroundStyle(.secondary)
            }
            Spacer(minLength:4)
            DialFace(state: app.streaming ? app.phase : (app.screen == .ready ? "finished" : "idle"), waiting:app.streaming ? app.waiting : 0).padding(.bottom,8)
            switch app.screen {
            case .searching:
                title("Connect your dial")
                note(app.message)
                ProgressView().controlSize(.small)
                note("Waveshare ESP32-S3 · 1.28″ Touch LCD")
            case .detected:
                title("USB device detected")
                note("Use the 1.28″ Waveshare ESP32-S3 Touch LCD only. Check firmware to set up a new board or update an existing dial.")
                primary("Connect existing dial") { app.run("connect") }
                Button("Check firmware…") { app.run("check") }
                Button("Scan again") { app.discover() }.buttonStyle(.link)
            case .progress:
                title(app.busy ? "Keep the dial connected" : "Checking the dial")
                note(app.message)
                if app.percent > 0 { ProgressView(value:Double(app.percent),total:100).frame(width:280) }
                else { ProgressView().controlSize(.small) }
                if app.busy { note("A full backup can take about 25 minutes. Keep your Mac awake and the lid open.") }
            case .checked:
                let installed = app.firmware == "installed"
                let fresh = app.firmware == "factory"
                title(installed ? "Dial firmware found" : "Compatible board")
                note("Waveshare ESP32-S3 · 16 MB flash")
                note(fresh ? "First we’ll save and verify a private 16 MB backup on this Mac. The original demo stays in its own slot." : "The original Waveshare demo is intact. Installing replaces only the dial application in the second slot.")
                primary(installed ? "Update firmware…" : (fresh ? "Install firmware…" : "Reinstall dial…")) { confirmation = installed ? "update" : (fresh ? "install" : "resume"); asking = true }
                if installed { Button("Switch to factory demo…") { confirmation = "factory"; asking = true } }
                Button("Back") { app.discover() }.buttonStyle(.link)
            case .ready:
                title("Your dial is ready")
                note("Connect to share project names, chat titles and activity with this dial over USB. The app reads local Codex sessions and can open chats on your Mac. Approvals stay in Codex.")
                project
                primary("Connect to Codex") { app.run("live") }
                Button("Back") { app.discover() }.buttonStyle(.link)
            case .live:
                title("Connected to Codex")
                HStack(spacing:20) {
                    metric(app.active,"Active"); metric(app.waiting,"Waiting"); metric(app.count,"Synced")
                }
                project
                HStack(spacing:22) {
                    if NSScreen.screens.contains(where:{$0.safeAreaInsets.top>0}) { Toggle("Notch eyes",isOn:$app.showNotch) }
                    Toggle("Open at login",isOn:Binding(get:{app.login},set:app.setLogin))
                }.toggleStyle(.switch)
                if !app.loginNotice.isEmpty { note(app.loginNotice) }
                HStack {
                    Button("Disconnect") { app.disconnect() }
                    primary("Keep in menu bar") { app.hideWindow?() }
                }
            case .retry:
                title("Connecting to your dial")
                note(app.message)
                ProgressView().controlSize(.small)
                Button("Disconnect") { app.disconnect() }
            case .error:
                title("Setup paused")
                note(app.message)
                primary("Scan again") { app.disconnect() }
            case .restored:
                title("Factory demo selected")
                note("Your board will boot the original demo. Check firmware again to reinstall the dial.")
                Button("Done") { app.discover() }
            }
            Spacer(minLength:4)
            HStack {
                if !app.backup.isEmpty {
                    Button("Reveal backup") { NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath:app.backup)]) }.buttonStyle(.link)
                }
                Spacer()
                Button("Quit") { NSApp.terminate(nil) }.disabled(app.busy).buttonStyle(.plain).foregroundStyle(.secondary)
            }.font(.caption)
        }.padding(26).frame(width:480,height:558)
        .alert(actionName+"?",isPresented:$asking){
            Button("Cancel",role:.cancel) { confirmation = "" }
            Button(actionName,role:.destructive) { let action=confirmation; confirmation=""; app.run(action) }
        } message:{
            Text(confirmation == "factory" ? "The board will start the factory demo. The dial stays in its second slot." : "This changes the firmware on USB device "+app.number+". Keep the cable connected until verification finishes.")
        }
    }
    private func metric(_ n:Int,_ label:String)->some View {
        VStack{Text(String(n)).font(.title2.monospacedDigit().bold());Text(label).font(.caption).foregroundStyle(.secondary)}
    }
    private var project: some View {
        Menu {
            Button("All projects") { app.folderChanged("") }
            Button("Choose folder…") {
                let p = NSOpenPanel();p.canChooseDirectories=true;p.canChooseFiles=false;p.allowsMultipleSelection=false
                if p.runModal() == .OK, let url=p.url { app.folderChanged(url.path) }
            }
        } label: {
            Text(app.folder.isEmpty ? "All projects" : URL(fileURLWithPath:app.folder).lastPathComponent).lineLimit(1)
        }.frame(width:210)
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
        window = NSWindow(contentRect:NSRect(x:0,y:0,width:480,height:558),styleMask:[.titled,.closable,.miniaturizable],backing:.buffered,defer:false)
        window.isReleasedWhenClosed=false;window.title="Agent Controller";window.delegate=self
        window.contentView=NSHostingView(rootView:Setup(app:model));window.center()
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
        menu.addItem(.separator())
        menu.addItem(withTitle:"Show Agent Controller",action:#selector(show),keyEquivalent:"").target=self
        if model.streaming && NSScreen.screens.contains(where:{$0.safeAreaInsets.top>0}) {
            menu.addItem(withTitle:model.showNotch ? "Hide notch eyes" : "Show notch eyes",action:#selector(toggleNotch),keyEquivalent:"").target=self
        }
        if model.streaming { menu.addItem(withTitle:"Disconnect",action:#selector(disconnect),keyEquivalent:"").target=self }
        if !model.busy { menu.addItem(withTitle:"Quit",action:#selector(quit),keyEquivalent:"q").target=self }
        item.menu=menu
    }
    @objc func show(){NSApp.activate(ignoringOtherApps:true);window.makeKeyAndOrderFront(nil)}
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
