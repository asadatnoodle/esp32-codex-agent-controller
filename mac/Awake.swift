import Foundation
import IOKit.pwr_mgt

/// Own only our idle-system assertion. Display sleep, lid close and manual
/// sleep retain their usual macOS behavior. Firmware installation is separate.
final class Awake {
    private var token: IOPMAssertionID?
    var held: Bool { token != nil }
    static let reason = "Codex is working with the ESP32 dial connected"

    @discardableResult
    func update(enabled: Bool, connected: Bool, phases: [String]) -> Bool {
        let working = phases.contains { $0 == "working" || $0 == "thinking" }
        if !enabled || !connected || !working {
            release()
        } else if token == nil {
            var id = IOPMAssertionID(0)
            let result = IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleSystemSleep as CFString,
                IOPMAssertionLevel(kIOPMAssertionLevelOn), Self.reason as CFString, &id)
            if result == kIOReturnSuccess { token = id }
        }
        return held
    }

    func release() {
        if let token {
            IOPMAssertionRelease(token)
            self.token = nil
        }
    }
    deinit { release() }
}
