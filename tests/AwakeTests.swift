import Foundation

@main struct AwakeTests {
    static func main() {
        let power = Awake()
        func count() -> Int {
            let task = Process(), pipe = Pipe()
            task.executableURL = URL(fileURLWithPath: "/usr/bin/pmset")
            task.arguments = ["-g", "assertions"]
            task.standardOutput = pipe
            try! task.run()
            let output = String(decoding:pipe.fileHandleForReading.readDataToEndOfFile(), as:UTF8.self)
            task.waitUntilExit()
            precondition(task.terminationStatus == 0)
            return output.split(separator:"\n").filter {
                $0.contains("pid " + String(ProcessInfo.processInfo.processIdentifier) + "(")
                    && $0.contains(Awake.reason) && $0.contains("PreventUserIdleSystemSleep")
            }.count
        }
        precondition(count() == 0)
        for phase in ["idle","review","stopped","blocked","finished","failed"] {
            precondition(!power.update(enabled:true,connected:true,phases:[phase]))
        }
        precondition(!power.update(enabled:true,connected:false,phases:["working"]))
        precondition(power.update(enabled:true,connected:true,phases:["thinking"]))
        precondition(power.update(enabled:true,connected:true,phases:["working","review"]))
        precondition(count() == 1)
        precondition(!power.update(enabled:true,connected:false,phases:["working"]))
        precondition(count() == 0)
        precondition(power.update(enabled:true,connected:true,phases:["working"]))
        precondition(!power.update(enabled:false,connected:true,phases:["working"]))
        precondition(count() == 0)
        precondition(power.update(enabled:true,connected:true,phases:["thinking"]))
        precondition(!power.update(enabled:true,connected:true,phases:[]))
        precondition(count() == 0)
        print("Verified idle sleep holds, deduplication and release with pmset")
    }
}
