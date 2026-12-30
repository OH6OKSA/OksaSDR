// A made-up AVFoundation for AudioTry.swift: one audio session, as strict as
// Apple's where the watch's two users of it could trip each other. It notes
// what is done wrong instead of stopping the program.
@_exported import Foundation

public enum Rig {
    public nonisolated(unsafe) static var category = "", active = false, faults: [String] = [], activations = 0
    public nonisolated(unsafe) static var activationTakes = 0.05, refuseLong = false, played = 0, engines: [Weak] = []
    public struct Weak { weak var engine: AVAudioEngine? }
    public static var playing: Bool { engines.contains { $0.engine?.isRunning == true && $0.engine?.plays == true } }
    public static var recording: Bool { engines.contains { $0.engine?.isRunning == true && $0.engine?.tapped == true } }
    static func changed() { for e in engines { e.engine?.stale = true } }
}

public typealias AVAudioFrameCount = UInt32
public enum AVAudioCommonFormat { case otherFormat, pcmFormatFloat32, pcmFormatInt16 }
open class AVAudioFormat: NSObject {
    public let sampleRate: Double
    public init?(standardFormatWithSampleRate r: Double, channels: UInt32) { sampleRate = r }
    public init?(commonFormat: AVAudioCommonFormat, sampleRate r: Double, channels: UInt32, interleaved: Bool) { sampleRate = r }
}
open class AVAudioBuffer: NSObject {}
open class AVAudioPCMBuffer: AVAudioBuffer {
    private let floats: UnsafeMutablePointer<UnsafeMutablePointer<Float>>, ints: UnsafeMutablePointer<UnsafeMutablePointer<Int16>>
    public var frameLength: AVAudioFrameCount = 0
    public init?(pcmFormat: AVAudioFormat, frameCapacity n: AVAudioFrameCount) {
        floats = .allocate(capacity: 1); floats[0] = .allocate(capacity: Int(n) + 1)
        ints = .allocate(capacity: 1); ints[0] = .allocate(capacity: Int(n) + 1); ints[0].initialize(repeating: 0, count: Int(n) + 1)
    }
    deinit { floats[0].deallocate(); floats.deallocate(); ints[0].deallocate(); ints.deallocate() }
    public var floatChannelData: UnsafePointer<UnsafeMutablePointer<Float>>? { UnsafePointer(floats) }
    public var int16ChannelData: UnsafePointer<UnsafeMutablePointer<Int16>>? { UnsafePointer(ints) }
}
open class AVAudioTime: NSObject {}
public enum AVAudioConverterInputStatus { case haveData, noDataNow, endOfStream }
public typealias NSErrorPointer = UnsafeMutablePointer<NSError?>?
open class AVAudioConverter: NSObject {
    public init?(from: AVAudioFormat, to: AVAudioFormat) {}
    public func convert(to b: AVAudioPCMBuffer, error: NSErrorPointer, withInputFrom: (AVAudioFrameCount, UnsafeMutablePointer<AVAudioConverterInputStatus>) -> AVAudioBuffer?) { b.frameLength = 1600 }
}
open class AVAudioNode: NSObject {}
open class AVAudioMixerNode: AVAudioNode {}
open class AVAudioPlayerNode: AVAudioNode {
    weak var engine: AVAudioEngine?
    private var on = false
    public func play() { if engine?.isRunning != true { Rig.faults.append("play without a running engine") }; on = true }
    public func stop() { on = false }
    public func scheduleBuffer(_ b: AVAudioPCMBuffer, completionHandler: (@Sendable () -> Void)? = nil) {
        if engine?.isRunning == true, on, Rig.active, Rig.category == "playback" { Rig.played += 1 }
        if let completionHandler { DispatchQueue.global().asyncAfter(deadline: .now() + 0.05, execute: completionHandler) }
    }
}
open class AVAudioInputNode: AVAudioNode {
    weak var engine: AVAudioEngine?
    public func outputFormat(forBus: Int) -> AVAudioFormat { AVAudioFormat(standardFormatWithSampleRate: 48000, channels: 1)! }
    public func installTap(onBus: Int, bufferSize: AVAudioFrameCount, format: AVAudioFormat?, block: @escaping (AVAudioPCMBuffer, AVAudioTime) -> Void) {
        if engine?.stale == true { Rig.faults.append("a tap on an engine from before the session changed: its format may be the old one, and Apple's stops the app") }
        if engine?.tapped == true { Rig.faults.append("two taps") }
        engine?.tapped = true
    }
    public func removeTap(onBus: Int) { engine?.tapped = false }
}
open class AVAudioEngine: NSObject {
    var stale = false, tapped = false, plays = false
    private var on = false, attached: [AVAudioNode] = []
    public let mainMixerNode = AVAudioMixerNode()
    public private(set) lazy var inputNode: AVAudioInputNode = { let n = AVAudioInputNode(); n.engine = self; return n }()
    public override init() { super.init(); Rig.engines.append(Rig.Weak(engine: self)) }
    public var isRunning: Bool { on && Rig.active }
    public func attach(_ n: AVAudioNode) { attached.append(n); (n as? AVAudioPlayerNode)?.engine = self; plays = true }
    public func connect(_ a: AVAudioNode, to: AVAudioNode, format: AVAudioFormat?) {}
    public func prepare() {}
    public func start() throws {
        guard Rig.active else { throw NSError(domain: "not active", code: 1) }
        if tapped, Rig.category != "record" { Rig.faults.append("the microphone in a session for \(Rig.category)") }
        if plays, Rig.category != "playback" { Rig.faults.append("the speaker in a session for \(Rig.category)") }
        on = true
    }
    public func stop() { on = false }
}
public struct AVAudioSessionActivationOptions: OptionSet, Sendable { public let rawValue: Int; public init(rawValue: Int) { self.rawValue = rawValue } }
open class AVAudioSession: NSObject {
    public enum Category: String { case record, playback, playAndRecord }
    public enum Mode { case `default` }
    public enum RouteSharingPolicy { case `default`, longFormAudio }
    public struct SetActiveOptions: OptionSet, Sendable { public let rawValue: Int; public init(rawValue: Int) { self.rawValue = rawValue }; public static let notifyOthersOnDeactivation = SetActiveOptions(rawValue: 1) }
    private nonisolated(unsafe) static let one = AVAudioSession()
    public class func sharedInstance() -> AVAudioSession { one }
    public func setCategory(_ c: Category, mode: Mode) throws { set(c) }
    public func setCategory(_ c: Category, mode: Mode, policy: RouteSharingPolicy) throws { set(c) }
    private func set(_ c: Category) {
        if Rig.recording, c != .record { Rig.faults.append("the session taken from the microphone") }
        if Rig.category != c.rawValue { Rig.category = c.rawValue; Rig.changed() }
    }
    public func setActive(_ a: Bool, options: SetActiveOptions = []) throws {
        if !a, Rig.playing || Rig.recording { Rig.faults.append("the session ended under somebody") }
        Rig.active = a
    }
    public func activate(options: AVAudioSessionActivationOptions = [], completionHandler: @escaping @Sendable (Bool, (any Error)?) -> Void) {
        Rig.activations += 1
        DispatchQueue.global().asyncAfter(deadline: .now() + Rig.activationTakes) {
            if !Rig.refuseLong { Rig.active = true }
            completionHandler(!Rig.refuseLong, nil)
        }
    }
}
open class AVAudioApplication: NSObject {
    public enum recordPermission { case undetermined, denied, granted }
    public class var shared: AVAudioApplication { AVAudioApplication() }
    public var recordPermission: recordPermission { .granted }
    public class func requestRecordPermission(completionHandler: @escaping (Bool) -> Void) {}
}
