import SwiftUI
import AppKit

struct Setup: View {
    @ObservedObject var app: Controller
    @State private var preferences = false
    @State private var confirmation = ""
    @State private var asking = false

    var body: some View {
        VStack(spacing:0) {
            ZStack {
                Text("Agent Controller").font(.system(size:14,weight:.semibold))
                HStack {
                    Spacer()
                    Button { preferences.toggle() } label: { Image(systemName:"slider.horizontal.3").frame(width:19,height:21) }
                        .buttonStyle(.glass).buttonBorderShape(.circle)
                        .accessibilityLabel("Settings").help("Settings")
                        .popover(isPresented:$preferences,arrowEdge:.bottom) { settings }
                }
            }.frame(height:50).padding(.horizontal,15)
            if app.streaming { dashboard } else { setup }
        }
        .frame(maxWidth:.infinity,maxHeight:.infinity)
        .glassEffect(.regular.tint(.black.opacity(0.06)),in:.rect)
        .preferredColorScheme(.dark)
        .alert("Couldn’t open this chat",isPresented:$app.openError){
            Button("OK") {}
        } message:{ Text("Check that Codex is installed and this chat is still available.") }
        .alert(actionName+"?",isPresented:$asking){
            Button("Cancel",role:.cancel) { confirmation = "" }
            Button(actionName,role:.destructive) { let action=confirmation; confirmation=""; app.run(action) }
        } message:{
            Text(confirmation == "factory" ? "The board will start the factory demo. The dial stays in its second slot." : "This changes the firmware on USB device "+app.number+". Keep the cable connected until verification finishes.")
        }
    }

    private func setting(_ title: String, _ binding: Binding<Bool>) -> some View {
        HStack {
            Text(title)
            Spacer()
            Toggle(title,isOn:binding).labelsHidden().toggleStyle(.switch)
        }.accessibilityElement(children:.combine)
    }

    private var settings: some View {
        VStack(alignment:.leading,spacing:16) {
            Text("Settings").font(.headline)
            VStack(alignment:.leading,spacing:10) {
                HStack {
                    Text("Face color")
                    Spacer()
                    Text(Controller.baseNames[app.baseIndex]).foregroundStyle(.secondary)
                }
                HStack(spacing:0) {
                    ForEach(Controller.baseNames.indices,id:\.self) { index in
                        if index>0 { Spacer() }
                        Button { app.baseIndex=index } label: {
                            Circle().fill(Color(dialRGB:dialColor(UInt32(index))))
                                .overlay(Circle().strokeBorder(.white.opacity(index==app.baseIndex ? 0.95:0.32),lineWidth:index==app.baseIndex ? 1.6:0.7))
                                .overlay { if index==app.baseIndex { Image(systemName:"checkmark").font(.system(size:12,weight:.semibold)).foregroundStyle(.white) } }
                                .frame(width:32,height:32).glassEffect(.regular.interactive(),in:.circle)
                        }.buttonStyle(.plain).accessibilityLabel(Controller.baseNames[index])
                            .accessibilityAddTraits(index==app.baseIndex ? .isSelected:[])
                            .help(Controller.baseNames[index])
                    }
                }
                if app.screen == .live && app.appliedBase == nil {
                    Text("Update the dial firmware to sync face colors.").font(.caption).foregroundStyle(.secondary)
                }
            }
            Divider()
            setting("Notch eyes",$app.showNotch)
            if app.showNotch {
                setting("Split across camera",$app.splitNotch)
            }
            setting("Open at login",Binding(get:{app.login},set:app.setLogin))
            if !app.loginNotice.isEmpty { note(app.loginNotice) }
            VStack(alignment:.leading,spacing:5) {
                setting("Keep Mac awake",$app.keepAwake)
                Text("While the dial is connected and Codex is working. The display can still sleep.")
                    .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal:false,vertical:true)
            }
            if !app.backup.isEmpty {
                Button("Reveal backup") { NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath:app.backup)]) }
            }
            Divider()
            HStack {
                if app.streaming {
                    Button("Disconnect dial") { preferences=false;app.disconnect() }
                }
                Spacer()
                Button("Quit") { NSApp.terminate(nil) }.disabled(app.busy)
            }
        }.padding(20).frame(width:290).buttonStyle(.glass).buttonBorderShape(.capsule)
    }

    private var headline: String {
        if app.waiting>0 { return app.waiting==1 ? "1 chat needs you" : "\(app.waiting) chats need you" }
        if app.screen == .retry && app.chats.isEmpty { return "Connecting to Codex" }
        if app.active==0 { return "All quiet" }
        return app.active==1 ? "1 active chat" : "\(app.active) active chats"
    }
    private var dashboard: some View {
        VStack(spacing:0) {
            DialFace(phase:app.phase,waiting:app.waiting,size:106)
                .glassEffect(.regular,in:.circle).padding(.top,7)
            Text(headline).font(.system(size:25,weight:.semibold,design:.rounded)).padding(.top,13)
            HStack(spacing:8) {
                Label(app.screen == .live ? "Dial connected" : "Waiting for dial to reconnect",
                      systemImage:app.screen == .live ? "cable.connector" : "arrow.triangle.2.circlepath")
                if app.keepingAwake {
                    Text("·")
                    Label("Mac awake",systemImage:"cup.and.saucer")
                }
            }.font(.system(size:12)).foregroundStyle(.white.opacity(0.74)).padding(.top,5)
            HStack {
                Text("Codex chats").font(.headline)
                Spacer()
                project.frame(maxWidth:210,alignment:.trailing)
            }.padding(.horizontal,6).padding(.top,20).padding(.bottom,9)
            if app.chats.isEmpty {
                Spacer()
                note(app.screen == .retry ? app.message : "No recent chats in this project.")
                Spacer()
            } else {
                ScrollView {
                    LazyVStack(spacing:8) {
                        ForEach(app.chats) { chat in
                            if chat.id == app.chats.first(where:{!$0.running})?.id {
                                Text("Recent").font(.subheadline.weight(.medium)).foregroundStyle(.white.opacity(0.74))
                                    .frame(maxWidth:.infinity,alignment:.leading).padding(.leading,6).padding(.top,5)
                            }
                            chatButton(chat)
                        }
                    }.padding(.horizontal,3).padding(.top,3).padding(.bottom,24)
                }.scrollIndicators(.automatic)
                .mask(LinearGradient(stops:[
                    .init(color:.black,location:0), .init(color:.black,location:0.92),
                    .init(color:.clear,location:1)
                ],startPoint:.top,endPoint:.bottom))
            }
            Button { app.hideWindow?() } label: {
                Label("Keep in menu bar",systemImage:"menubar.rectangle").frame(minWidth:158)
            }.controlSize(.large).buttonStyle(.glass).padding(.top,13).padding(.bottom,21)
        }.padding(.horizontal,21)
    }

    private func chatButton(_ chat: Chat) -> some View {
        Button { app.openChat(chat) } label: {
            HStack(spacing:13) {
                DialFace(phase:chat.eyes,waiting:chat.phase=="review" ? 1:0,size:38,mini:true)
                VStack(alignment:.leading,spacing:3) {
                    HStack(spacing:6) {
                        Text(chat.project).fontWeight(.medium)
                        Text("·")
                        Text(chat.status)
                    }.font(.system(size:11)).foregroundStyle(.white.opacity(0.74))
                    Text(chat.title).font(.system(size:14,weight:.medium))
                    if chat.running { Text(chat.activity).foregroundStyle(.white.opacity(0.74)).font(.system(size:12)).lineLimit(2).fixedSize(horizontal:false,vertical:true) }
                }.lineLimit(1).frame(maxWidth:.infinity,alignment:.leading)
                Image(systemName:"arrow.up.right").foregroundStyle(.white.opacity(0.74)).font(.callout)
            }.padding(.horizontal,16).padding(.vertical,13).frame(maxWidth:.infinity).contentShape(Rectangle())
                .glassEffect(.regular.interactive(),in:.rect(cornerRadius:20))
        }.buttonStyle(.plain)
         .help(chat.title+"\n"+chat.activity)
    }
    private func title(_ text: String) -> some View {
        Text(text).font(.system(size:25,weight:.semibold,design:.rounded))
    }
    private func note(_ text: String) -> some View {
        Text(text).foregroundStyle(.white.opacity(0.74)).multilineTextAlignment(.center).lineSpacing(3).fixedSize(horizontal:false,vertical:true).frame(maxWidth:370)
    }
    private func primary(_ text: String, _ action: @escaping ()->Void) -> some View {
        Button(action:action) { Text(text).frame(minWidth:175) }.buttonStyle(.glassProminent).controlSize(.large)
    }
    private var actionName: String {
        switch confirmation {
        case "factory": return "Switch to factory demo"
        case "update": return "Update firmware"
        case "resume": return "Reinstall dial"
        default: return "Install firmware"
        }
    }
    private var setup: some View {
        VStack(spacing:16) {
            Spacer()
            DialFace(phase:app.screen == .ready ? "finished":"idle",size:128)
                .glassEffect(.regular,in:.circle).padding(.bottom,5)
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
                Button("Scan again") { app.discover() }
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
                Button("Back") { app.discover() }
            case .ready:
                title("Your dial is ready")
                note("Connect to share project names, chat titles and activity with this dial over USB. The app reads local Codex sessions and can open chats on your Mac. Approvals stay in Codex.")
                project
                primary("Connect to Codex") { app.run("live") }
                Button("Back") { app.discover() }
            case .live, .retry: EmptyView()
            case .error:
                title("Setup paused")
                note(app.message)
                primary("Scan again") { app.disconnect() }
            case .restored:
                title("Factory demo selected")
                note("Your board will boot the original demo. Check firmware again to reinstall the dial.")
                Button("Done") { app.discover() }
            }
            Spacer()
        }.padding(.horizontal,26).padding(.bottom,34).buttonStyle(.glass)
    }
    private var project: some View {
        Menu {
            Button("All projects") { app.folderChanged("") }
            Button("Choose folder…") {
                let p = NSOpenPanel();p.canChooseDirectories=true;p.canChooseFiles=false;p.allowsMultipleSelection=false
                if p.runModal() == .OK, let url=p.url { app.folderChanged(url.path) }
            }
        } label: {
            Label(app.folder.isEmpty ? "All projects" : URL(fileURLWithPath:app.folder).lastPathComponent,systemImage:"folder").lineLimit(1).truncationMode(.middle)
        }.menuStyle(.button).buttonStyle(.plain).padding(.horizontal,11).padding(.vertical,6).glassEffect(.regular.interactive(),in:.capsule)
    }
}
