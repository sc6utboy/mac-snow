// Draws the MacSnow app icon. Usage: swift tools/make_icon.swift out.png
// Rebuild the .icns with tools/make_icns.sh.
import AppKit

let size = 1024
let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: size, pixelsHigh: size,
    bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
    colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
NSGraphicsContext.saveGraphicsState()
NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)

// Night-sky tile.
let tile = NSBezierPath(roundedRect: NSRect(x: 100, y: 100, width: 824, height: 824),
                        xRadius: 185, yRadius: 185)
NSGradient(starting: NSColor(red: 0.07, green: 0.12, blue: 0.25, alpha: 1),
           ending: NSColor(red: 0.25, green: 0.44, blue: 0.68, alpha: 1))!.draw(in: tile, angle: 90)
tile.addClip()

// A window with a rounded top.
NSColor(red: 0.80, green: 0.85, blue: 0.92, alpha: 1).setFill()
NSBezierPath(roundedRect: NSRect(x: 210, y: 40, width: 604, height: 420), xRadius: 90, yRadius: 90).fill()
for (i, c) in [NSColor.systemRed, NSColor.systemYellow, NSColor.systemGreen].enumerated() {
    c.setFill()
    NSBezierPath(ovalIn: NSRect(x: 280 + CGFloat(i) * 70, y: 330, width: 44, height: 44)).fill()
}

// Snow cap lying on it.
let snow = NSBezierPath()
snow.move(to: NSPoint(x: 222, y: 420))
snow.curve(to: NSPoint(x: 340, y: 552), controlPoint1: NSPoint(x: 216, y: 500), controlPoint2: NSPoint(x: 266, y: 556))
snow.curve(to: NSPoint(x: 520, y: 530), controlPoint1: NSPoint(x: 405, y: 548), controlPoint2: NSPoint(x: 440, y: 510))
snow.curve(to: NSPoint(x: 690, y: 548), controlPoint1: NSPoint(x: 590, y: 550), controlPoint2: NSPoint(x: 625, y: 576))
snow.curve(to: NSPoint(x: 802, y: 420), controlPoint1: NSPoint(x: 765, y: 535), controlPoint2: NSPoint(x: 810, y: 490))
snow.curve(to: NSPoint(x: 724, y: 460), controlPoint1: NSPoint(x: 785, y: 448), controlPoint2: NSPoint(x: 757, y: 460))
snow.line(to: NSPoint(x: 300, y: 460))
snow.curve(to: NSPoint(x: 222, y: 420), controlPoint1: NSPoint(x: 267, y: 460), controlPoint2: NSPoint(x: 239, y: 448))
NSColor.white.setFill()
snow.fill()

// Falling flake.
NSColor.white.setStroke()
let c = NSPoint(x: 512, y: 745)
for k in 0..<6 {
    let a = CGFloat(k) * .pi / 3 + .pi / 2
    func pt(_ r: CGFloat, _ off: CGFloat = 0) -> NSPoint {
        NSPoint(x: c.x + r * cos(a + off), y: c.y + r * sin(a + off))
    }
    let arm = NSBezierPath()
    arm.lineWidth = 22
    arm.lineCapStyle = .round
    arm.move(to: c); arm.line(to: pt(120))
    arm.move(to: pt(66)); arm.line(to: pt(104, 0.30))
    arm.move(to: pt(66)); arm.line(to: pt(104, -0.30))
    arm.stroke()
}

NSGraphicsContext.restoreGraphicsState()
try! rep.representation(using: .png, properties: [:])!
    .write(to: URL(fileURLWithPath: CommandLine.arguments[1]))
