// OksaSDR on an Apple Watch (roadmap 531): a remote control of the OksaSDR on
// the iPhone: the frequency by the crown, the band, the mode, the S meter on
// the rim, mute, and PTT when the iPhone's Setup allows it. NOT COMPILED YET
// (no Mac here): the first build is the cloud's.
import SwiftUI

@main
struct OksaWatchApp: App {
    @StateObject private var link = PhoneLink()
    @Environment(\.scenePhase) private var phase
    var body: some Scene {
        WindowGroup {
            RadioView().environmentObject(link)
        }
        // The wrist turned away or another app in front: nothing goes on transmitting.
        .onChange(of: phase, initial: true) { _, now in now == .active ? link.start() : link.stop() }
    }
}
