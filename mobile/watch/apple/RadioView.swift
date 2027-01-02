// The watch's page: the same parts in the same order as on Wear OS
// (WatchActivity.java), sized by the watch's width and height, so that every
// Apple Watch shows the same picture. The system's clock keeps its corner.
import SwiftUI

private extension Color {
    static let page = Color(red: 0.059, green: 0.078, blue: 0.098)
    static let key = Color(red: 0.176, green: 0.224, blue: 0.282)
    static let chosen = Color(red: 0.106, green: 0.435, blue: 0.792)
    static let meter = Color(red: 0.247, green: 0.714, blue: 1)
    static let dim = Color(red: 0.545, green: 0.588, blue: 0.639)
    static let onAir = Color(red: 0.827, green: 0.212, blue: 0.212)
    static let otherAir = Color(red: 0.376, green: 0.125, blue: 0.133)
    static let amber = Color(red: 1, green: 0.757, blue: 0.329)
    static let soon = Color(red: 1, green: 0.878, blue: 0.541)     // on the red: the time limit is near
}

/// Meant to be close to the glass's own corners; checked on the simulators.
private let corner: CGFloat = 0.25

struct RadioView: View {
    @EnvironmentObject private var link: PhoneLink
    @State private var step = 100
    @State private var stepShown = false
    @State private var crown = 0.0
    @State private var taken = 0.0
    @State private var choosing: Choice?
    @FocusState private var turning: Bool
    @Environment(\.isLuminanceReduced) private var reduced     // the wrist is down, the screen dimmed

    enum Choice: Identifiable { case band, mode; var id: Self { self } }

    private var s: RadioState { link.state }
    private var tx: Bool { s.tx && !link.quiet && !link.resting }
    private var withPtt: Bool { s.connected && s.over > 0 }

    var body: some View {
        GeometryReader { room in
            let w = room.size.width, h = room.size.height
            ZStack(alignment: .topLeading) {
                link.resting || link.dim ? Color.black : Color.page
                MeterRim(dbm: s.connected && !link.quiet && !link.resting ? s.dbm : nil, tx: tx, lowest: withPtt ? 0.585 : 0.80)
                if link.resting {           // the last frequency in grey, nothing to press
                    Text("OksaSDR").font(.system(size: w * 0.085, weight: .bold)).foregroundStyle(Color.dim)
                        .frame(width: w * 0.51, height: h * 0.10, alignment: .leading).offset(x: w * 0.135, y: h * 0.055)
                    Text(shown(link.hz)).monospacedDigit().font(.system(size: w * 0.20, weight: .bold)).foregroundStyle(Color.dim).lineLimit(1)
                        .minimumScaleFactor(0.5).frame(width: w * 0.88, height: h * 0.18).offset(x: w * 0.06, y: h * 0.17)
                } else if s.connected {
                    reading.font(.system(size: w * 0.085, weight: .bold))
                        .frame(width: w * 0.51, height: h * 0.10, alignment: .leading).offset(x: w * 0.135, y: h * 0.055)
                    if withPtt { full(w, h) } else { receiveOnly(w, h) }
                } else {
                    advice(w).frame(width: w, height: h)
                }
                if link.locked { stopAnywhere.frame(width: w, height: h) }
            }
        }
        .ignoresSafeArea()
        .onChange(of: reduced, initial: true) { _, now in link.follow(reduced: now) }
        .focusable(s.connected)
        .focused($turning)
        .digitalCrownRotation($crown, from: -100_000, through: 100_000, by: 1, sensitivity: .medium, isContinuous: false, isHapticFeedbackEnabled: true)
        .onChange(of: crown) { _, now in
            let whole = Int((now - taken).rounded(.towardZero))
            if whole != 0 {
                taken += Double(whole)
                link.tune(steps: whole, of: step)
            }
        }
        .onAppear {
            turning = true
            if link.showBands { choosing = .band }
            if link.showModes { choosing = .mode }
        }
        .sheet(item: $choosing) { what in
            Chooser(words: what == .band ? s.bands : s.modes, now: what == .band ? s.band : s.mode) { picked in
                link.send([what == .band ? "band" : "mode": picked])
                choosing = nil
            }
        }
    }

    // On the air by a tap: the next touch ends it, wherever it falls: as the
    // finger comes down, or, from the dimmed screen, as a tap.
    private var stopAnywhere: some View {
        Button { link.endTapped() } label: { Color.clear.contentShape(Rectangle()) }
            .buttonStyle(.plain)
            .simultaneousGesture(DragGesture(minimumDistance: 0).onChanged { _ in link.endTapped() })
            .accessibilityLabel("Stop transmitting")
    }

    @ViewBuilder private func full(_ w: CGFloat, _ h: CGFloat) -> some View {
        let key = CGSize(width: w * 0.287, height: h * 0.20)
        frequency.font(.system(size: w * 0.20, weight: .bold)).frame(width: w * 0.88, height: h * 0.18).offset(x: w * 0.06, y: h * 0.17)
        if !link.dim {
            band(w).frame(width: key.width, height: key.height).offset(x: w * 0.05, y: h * 0.375)
            mode(w).frame(width: key.width, height: key.height).offset(x: w * 0.3565, y: h * 0.375)
            mute(w).frame(width: key.width, height: key.height).offset(x: w * 0.663, y: h * 0.375)
        }
        PttArea(width: w).frame(width: w * 0.97, height: h * 0.393).offset(x: w * 0.015, y: h * 0.595)
    }

    // PTT is off in the iPhone's Setup: its room goes to the rest.
    @ViewBuilder private func receiveOnly(_ w: CGFloat, _ h: CGFloat) -> some View {
        frequency.font(.system(size: w * 0.205, weight: .bold)).frame(width: w * 0.88, height: h * 0.21).offset(x: w * 0.06, y: h * 0.20)
        band(w).frame(width: w * 0.42, height: h * 0.235).offset(x: w * 0.07, y: h * 0.45)
        mode(w).frame(width: w * 0.42, height: h * 0.235).offset(x: w * 0.51, y: h * 0.45)
        mute(w).frame(width: w * 0.86, height: h * 0.235).offset(x: w * 0.07, y: h * 0.71)
    }

    private var reading: some View {
        Group {
            if link.quiet {
                Text("Link lost").foregroundStyle(Color.amber)
            } else if tx {
                Text(s.swr >= 1 ? "\(Int(s.watts.rounded())) W · SWR \(String(format: "%.1f", s.swr))" : "\(Int(s.watts.rounded())) W").foregroundStyle(link.dim ? Color.dim : .white)
            } else if stepShown {
                Text(stepWords).foregroundStyle(.white)
            } else {
                Text(s.s).foregroundStyle(Color.meter)
            }
        }
        .lineLimit(1).minimumScaleFactor(0.6)
    }

    // A tap moves the step to the next digit, the one the crown turns.
    private var frequency: some View {
        let all = shown(link.hz)
        let at = all.index(all.endIndex, offsetBy: step >= 10_000 ? -5 : step >= 1000 ? -4 : step >= 100 ? -2 : -1)
        let ink = link.quiet || link.dim ? Color.dim : .white
        let digit = Text(String(all[at])).foregroundColor(tx || link.quiet ? ink : .meter).underline(!tx && !link.quiet)
        return (Text(String(all[..<at])) + digit + Text(String(all[all.index(after: at)...])))
            .monospacedDigit().foregroundStyle(ink).lineLimit(1).minimumScaleFactor(0.5)
            .contentShape(Rectangle())
            .onTapGesture {
                let steps = [10, 100, 1000, 10_000]
                step = steps[((steps.firstIndex(of: step) ?? 0) + 1) % steps.count]
                stepShown = true
                DispatchQueue.main.asyncAfter(deadline: .now() + 1.5) { stepShown = false }
            }
            .accessibilityLabel(all).accessibilityHint(stepWords).accessibilityAddTraits(.isButton)
    }

    private func band(_ w: CGFloat) -> some View { key(s.band, w) { choosing = .band } }
    private func mode(_ w: CGFloat) -> some View { key(s.mode, w) { choosing = .mode } }
    private func mute(_ w: CGFloat) -> some View { key(s.mute ? "Muted" : "Mute", w, color: s.mute ? .onAir : .key) { link.send(["mute": !s.mute]) } }

    // The iPhone takes nothing but PTT while the radio transmits.
    private func key(_ words: String, _ w: CGFloat, color: Color = .key, _ does: @escaping () -> Void) -> some View {
        Button(action: does) {
            Text(words).font(.system(size: w * 0.08, weight: .medium)).lineLimit(1).minimumScaleFactor(0.7)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .background(color, in: RoundedRectangle(cornerRadius: w * 0.06))
        }
        .buttonStyle(.plain).disabled(tx || link.quiet).opacity(tx || link.quiet ? 0.4 : 1)
    }

    private func advice(_ w: CGFloat) -> some View {
        VStack(spacing: 6) {
            Text(link.phoneThere ? "Connect to a radio on the iPhone" : "Open OksaSDR on the iPhone").font(.system(size: w * 0.09, weight: .bold))
            if !link.phoneThere {
                Text("Its Setup › App › Watch has to be on.").font(.system(size: w * 0.07)).foregroundStyle(Color.dim)
            }
        }
        .multilineTextAlignment(.center).padding(.horizontal, w * 0.09)
    }

    private var stepWords: String { step >= 1000 ? "Step \(step / 1000) kHz" : "Step \(step) Hz" }
}

func shown(_ hz: Int) -> String { String(format: "%d.%03d.%02d", hz / 1_000_000, hz / 1000 % 1000, hz / 10 % 100) }

/// PTT: the whole lower part of the watch. Hold to talk: it transmits while a
/// finger is on it. Tap on / off: a tap begins the over; its end is the page's (stopAnywhere).
private struct PttArea: View {
    @EnvironmentObject private var link: PhoneLink
    @GestureState private var finger = false        // false by itself when the system takes the touch away
    let width: CGFloat

    var body: some View {
        if link.state.tap {
            area.onTapGesture { link.tap() }.accessibilityAddTraits(.isButton)
        } else {
            area.gesture(DragGesture(minimumDistance: 0).updating($finger) { _, down, _ in down = true })
                .onChange(of: finger) { _, down in down ? link.press() : link.release() }
                .onDisappear { link.release() }
        }
    }

    private var area: some View {
        let look = words, shape = RoundedRectangle(cornerRadius: width * (corner - 0.02))
        return shape.fill(link.dim ? Color.black : look.fill)       // dimmed: a line in place of the colour
            .overlay { if link.dim { shape.strokeBorder(look.fill, lineWidth: 2) } }
            .overlay {
                VStack(spacing: 2) {
                    if look.note {
                        Text(look.big).font(.system(size: width * 0.075)).multilineTextAlignment(.center).lineLimit(3).minimumScaleFactor(0.8)
                    } else {
                        Text(look.big).font(.system(size: width * 0.125, weight: .bold))
                        let soon = link.held && link.state.left >= 0
                        Text(look.small).font(.system(size: width * (soon ? 0.085 : 0.072), weight: soon ? .bold : .regular))
                            .foregroundStyle(soon && !link.dim ? Color.soon : link.dim ? look.fill : look.ink)
                    }
                }
                .foregroundStyle(link.dim ? look.fill : look.ink).padding(.horizontal, width * 0.08)
            }
            .contentShape(Rectangle())
            .accessibilityElement().accessibilityLabel(look.big + ". " + look.small)
    }

    private var words: (big: String, small: String, fill: Color, ink: Color, note: Bool) {
        let s = link.state
        if link.quiet {
            let was = s.tx || !link.note.isEmpty
            return (was ? "The iPhone stops transmitting by itself." : "Link lost", "", .key, .amber, was)
        }
        if s.tx {
            guard s.mine else { return ("On air", "from the iPhone", .otherAir, .white, false) }
            let t = Int(Date().timeIntervalSince(link.onAirSince ?? Date()))
            let time = String(format: "%d:%02d", t / 60, t % 60)
            let small = !link.held ? time : s.left >= 0 ? "Stops in \(s.left) s" : time + (s.tap ? " · tap to stop" : " · lift to stop")
            return (link.locked ? "On air ■" : "On air", small, .onAir, .white, false)
        }
        if link.held { return ("Keying", "waiting for the radio", .amber, .page, false) }
        if !link.note.isEmpty { return (link.note, "", .key, .amber, true) }
        if !s.why.isEmpty { return (s.why, "", .key, .amber, true) }
        let mic = s.mic == "watch" ? "Watch microphone" : s.mic == "radio" ? "Radio microphone" : "iPhone microphone"
        return (s.tap ? "Tap to talk" : "Hold to talk", s.txHz > 0 ? "TX " + shown(s.txHz) : mic, .key, .white, false)
    }
}

private struct Chooser: View {
    let words: [String], now: String, pick: (String) -> Void
    var body: some View {
        ScrollView {
            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 4), count: 3), spacing: 4) {
                ForEach(words, id: \.self) { word in
                    Button { pick(word) } label: {
                        Text(word).font(.system(size: 16, weight: .medium)).lineLimit(1).minimumScaleFactor(0.6)
                            .frame(maxWidth: .infinity, minHeight: 44)
                            .background(word == now ? Color.chosen : Color.key, in: RoundedRectangle(cornerRadius: 12))
                    }
                    .buttonStyle(.plain)
                }
            }
            // Clear of the glass's round corners.
            .padding(.horizontal, 7).padding(.bottom, 18)
        }
    }
}

/// The S meter round the rim, from the PTT area up the left side and over the
/// top; S9 a little past the middle. It ends before the system's clock, whose
/// last digit it would cross in the corner; on the air it is red, and goes on
/// under the clock down the right side.
private struct MeterRim: View {
    let dbm: Double?, tx: Bool, lowest: CGFloat
    var body: some View {
        let part = dbm.map { v -> Double in
            let c = max(-127, min(-13, v))
            return c <= -73 ? 0.6 * (c + 127) / 54 : 0.6 + 0.4 * (c + 73) / 60
        } ?? 0
        let line = StrokeStyle(lineWidth: 5, lineCap: .round)
        ZStack {
            Rim(lowest: lowest, right: tx).stroke(tx ? Color.onAir : Color(red: 0.137, green: 0.176, blue: 0.224), style: line)
            if !tx, part > 0 {
                Rim(lowest: lowest).trim(from: 0, to: min(part, 0.6)).stroke(Color.meter, style: line)
                if part > 0.6 { Rim(lowest: lowest).trim(from: 0.6, to: part).stroke(Color.onAir, style: line) }
                Rim(lowest: lowest).trim(from: 0.597, to: 0.603).stroke(Color.white, lineWidth: 5)
            }
        }
        .accessibilityHidden(true)
    }
}

private struct Rim: Shape {
    let lowest: CGFloat
    var right = false
    func path(in all: CGRect) -> Path {
        let r = all.insetBy(dx: 4, dy: 4), c = all.width * corner, low = all.height * lowest
        var p = Path()
        p.move(to: CGPoint(x: r.minX, y: low))
        p.addLine(to: CGPoint(x: r.minX, y: r.minY + c))
        p.addArc(center: CGPoint(x: r.minX + c, y: r.minY + c), radius: c, startAngle: .degrees(180), endAngle: .degrees(270), clockwise: false)
        p.addLine(to: CGPoint(x: r.maxX - c, y: r.minY))
        p.addArc(center: CGPoint(x: r.maxX - c, y: r.minY + c), radius: c, startAngle: .degrees(270), endAngle: .degrees(295), clockwise: false)
        if right {
            let on = Angle.degrees(-12)
            p.move(to: CGPoint(x: r.maxX - c + c * cos(on.radians), y: r.minY + c + c * sin(on.radians)))
            p.addArc(center: CGPoint(x: r.maxX - c, y: r.minY + c), radius: c, startAngle: on, endAngle: .degrees(0), clockwise: false)
            p.addLine(to: CGPoint(x: r.maxX, y: low))
        }
        return p
    }
}
