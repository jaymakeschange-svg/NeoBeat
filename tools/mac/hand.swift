// A hand and an eye for tools/mac/first_open.sh: it reads the words on the screen and clicks on them, as a person does. (macOS lets no
// script look inside the windows in which it asks for permission; what is on the screen can be read by anybody.)
//   hand words <picture>            every word in it, from the top
//   hand has <picture> <words>      ends with 0 if they are there
//   hand click <picture> <words> [first]    clicks where they stand (the lowest place if there are several, or the first)
//   hand key <code>   hand type <text>   hand wheel <lines>
import AppKit
import Vision

let a = CommandLine.arguments, area = CGDisplayBounds(CGMainDisplayID())
func words (_ path: String) -> [(String, CGPoint)]
{
    guard let d = NSImage (contentsOfFile: path), let c = d.cgImage (forProposedRect: nil, context: nil, hints: nil) else { return [] }
    // (a Mac that is itself a program on another one has no graphics chip to think with; and where even that fails, the quick way)
    var seen: [VNRecognizedTextObservation] = []
    for level in [VNRequestTextRecognitionLevel.accurate, .fast] where seen.isEmpty
    {
        let r = VNRecognizeTextRequest(); r.recognitionLevel = level; r.usesLanguageCorrection = false; r.recognitionLanguages = ["en-US"]; r.usesCPUOnly = true
        do { try VNImageRequestHandler (cgImage: c).perform ([r]) } catch { FileHandle.standardError.write ("reading failed: \(error)\n".data (using: .utf8)!) }
        seen = r.results ?? []
    }
    let all = seen.compactMap { o -> (String, CGPoint)? in guard let t = o.topCandidates (1).first else { return nil }; return (t.string, CGPoint (x: o.boundingBox.midX * area.width, y: (1 - o.boundingBox.midY) * area.height)) }
    return all.sorted { $0.1.y < $1.1.y }
}
func mouse (_ t: CGEventType, _ p: CGPoint) { CGEvent (mouseEventSource: nil, mouseType: t, mouseCursorPosition: p, mouseButton: .left)?.post (tap: .cghidEventTap); usleep (150_000) }
func key (_ code: CGKeyCode) { for down in [true, false] { CGEvent (keyboardEventSource: nil, virtualKey: code, keyDown: down)?.post (tap: .cghidEventTap); usleep (60_000) } }
func same (_ s: String, _ t: String) -> Bool { s.lowercased() == t.lowercased() }
switch a.count > 1 ? a[1] : ""
{
    case "words": for (t, p) in words (a[2]) where p.y > 30 && p.y < area.height * 0.92 { print (String (format: "%5d %5d  ", Int (p.x), Int (p.y)) + t) }
    case "has": exit (words (a[2]).contains { $0.0.lowercased().contains (a[3].lowercased()) } ? 0 : 1)
    case "click":
        let places = words (a[2]).filter { same ($0.0, a[3]) && $0.1.y < area.height * 0.92 }
        guard let w = a.count > 4 ? places.first : places.last else { print ("NOT ON THE SCREEN: \(a[3])"); exit (1) }
        mouse (.mouseMoved, w.1); mouse (.leftMouseDown, w.1); mouse (.leftMouseUp, w.1); print ("clicked \(a[3]) at \(Int (w.1.x)), \(Int (w.1.y)) of \(Int (area.width)) x \(Int (area.height))")
    case "at": let p = CGPoint (x: (Double (a[2]) ?? 0) * area.width, y: (Double (a[3]) ?? 0) * area.height); mouse (.mouseMoved, p); mouse (.leftMouseDown, p); mouse (.leftMouseUp, p); print ("clicked at \(p)")
    case "key": key (CGKeyCode (Int (a[2]) ?? 0))
    case "type": for u in a[2].utf16 { var c = u; for down in [true, false] { let e = CGEvent (keyboardEventSource: nil, virtualKey: 0, keyDown: down); e?.keyboardSetUnicodeString (stringLength: 1, unicodeString: &c); e?.post (tap: .cghidEventTap); usleep (40_000) } }
    case "wheel": CGEvent (mouseEventSource: nil, mouseType: .mouseMoved, mouseCursorPosition: CGPoint (x: area.width * 0.6, y: area.height * 0.5), mouseButton: .left)?.post (tap: .cghidEventTap); usleep (200_000); for _ in 0..<10 { CGEvent (scrollWheelEvent2Source: nil, units: .line, wheelCount: 1, wheel1: Int32 (a[2]) ?? -5, wheel2: 0, wheel3: 0)?.post (tap: .cghidEventTap); usleep (60_000) }
    default: print ("see the top of hand.swift"); exit (2)
}
