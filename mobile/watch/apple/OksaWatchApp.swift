// OksaSDR on an Apple Watch (roadmap 531): a remote control of the OksaSDR on
// the iPhone: the frequency by the crown, the band, the mode, the S meter on
// the rim, mute, and PTT when the iPhone's Setup allows it. Compiled
// and shown on GitHub's Mac since 2026-12-30 (mobile-watch.yml, run 52751141911);
// not yet tried on a real watch.
import SwiftUI

@main
struct OksaWatchApp: App {
    @StateObject private var link = PhoneLink()
    @Environment(\.scenePhase) private var phase
    var body: some Scene {
        WindowGroup {
            RadioView().environmentObject(link)
        }
        .onChange(of: phase, initial: true) { _, now in link.follow(active: now == .active) }
    }
}
