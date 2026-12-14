// Renders packaging/PlusLogo.svg (white artwork) to a transparent PNG tinted off-white: swift render_plus.swift in.svg out.png width
import AppKit
let a = CommandLine.arguments
guard let img = NSImage(contentsOf: URL(fileURLWithPath: a[1])) else { print("cannot load svg"); exit(1) }
let w = Int(a[3])!, h = Int(CGFloat(w) * img.size.height / img.size.width)
let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: w, pixelsHigh: h, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
NSGraphicsContext.saveGraphicsState()
NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
let r = NSRect(x: 0, y: 0, width: w, height: h)
img.draw(in: r)
NSColor(red: 0.93, green: 0.92, blue: 0.86, alpha: 1).setFill()
r.fill(using: .sourceIn)          // keep the artwork's alpha, replace white by the logo cream
NSGraphicsContext.restoreGraphicsState()
try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: a[2]))
