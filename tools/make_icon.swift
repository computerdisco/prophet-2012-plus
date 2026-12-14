// Renders the app icon (1024x1024 PNG): black macOS-style squircle with the "prophet 2012" logo.
import AppKit

let size: CGFloat = 1024
let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(size), pixelsHigh: Int(size), bitsPerSample: 8,
                           samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
NSGraphicsContext.saveGraphicsState()
NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
let ctx = NSGraphicsContext.current!.cgContext

// icon body: 824pt squircle inside the 1024 canvas (macOS icon grid), soft shadow
let body = NSRect(x: 100, y: 100, width: 824, height: 824)
let path = NSBezierPath(roundedRect: body, xRadius: 185, yRadius: 185)
ctx.saveGState()
ctx.setShadow(offset: CGSize(width: 0, height: -14), blur: 28, color: NSColor.black.withAlphaComponent(0.5).cgColor)
NSColor(red: 0.08, green: 0.08, blue: 0.09, alpha: 1).setFill()
path.fill()
ctx.restoreGState()
path.addClip()
// subtle top light, like a matte panel
let grad = NSGradient(colors: [NSColor(white: 0.20, alpha: 1), NSColor(white: 0.07, alpha: 1)])!
grad.draw(in: body, angle: -90)

let cream = NSColor(red: 0.93, green: 0.92, blue: 0.86, alpha: 1)
let teal = NSColor(red: 0.24, green: 0.69, blue: 0.67, alpha: 1)
let blue = NSColor(red: 0.27, green: 0.47, blue: 0.80, alpha: 1)
func makeFont(_ pt: CGFloat) -> NSFont { NSFont(name: "Impact", size: pt) ?? NSFont.boldSystemFont(ofSize: pt) }
func attr(_ s: String, _ c: NSColor, _ pt: CGFloat) -> NSAttributedString {
    NSAttributedString(string: s, attributes: [.font: makeFont(pt), .foregroundColor: c, .kern: -2])
}
// The front-panel lettering is tall and narrow: Impact is condensed horizontally (sx) to match.
let sx: CGFloat = 0.62
let sy: CGFloat = 1.10
let targetWidth: CGFloat = 295
var pt: CGFloat = 200
var a1 = attr("prophet", cream, pt)
pt = pt * targetWidth / (a1.size().width * sx)
a1 = attr("prophet", cream, pt)
let a2 = attr("2012", teal, pt)
let s1 = a1.size(), s2 = a2.size()
let w1 = s1.width * sx, w2 = s2.width * sx
// the real "plus +" artwork from the Prophet 2002 plus (packaging/plus_logo.png), right after 2012
let plusImg = NSImage(contentsOfFile: CommandLine.arguments[2])!
let plusW: CGFloat = 345
let plusH = plusW * plusImg.size.height / plusImg.size.width
let block = (s1.height * 0.72 + s2.height * 0.86) * sy
let lx = (size - (w1 + plusW + 6 + 112)) / 2 + 112
let yTop = 575 + block / 2
let y1 = yTop - s1.height * 0.86 * sy
func drawCondensed(_ a: NSAttributedString, x: CGFloat, y: CGFloat) {
    ctx.saveGState()
    ctx.translateBy(x: x, y: y)
    ctx.scaleBy(x: sx, y: sy)
    a.draw(at: NSPoint(x: 0, y: 0))
    ctx.restoreGState()
}
drawCondensed(a1, x: lx, y: y1)
let y2 = y1 - s2.height * 0.84 * sy
drawCondensed(a2, x: lx + w1 - w2, y: y2)
plusImg.draw(in: NSRect(x: lx + w1 + 4, y: y2 - plusH * 0.30, width: plusW, height: plusH))

// blue triangle pointing at the lettering
let ty = y1 + s1.height * 0.40 * sy
let tri = NSBezierPath()
tri.move(to: NSPoint(x: lx - 112, y: ty + 52))
tri.line(to: NSPoint(x: lx - 112, y: ty - 52))
tri.line(to: NSPoint(x: lx - 28, y: ty))
tri.close()
blue.setFill()
tri.fill()

// thin teal rule like the front-panel group bars
teal.setFill()

NSGraphicsContext.restoreGraphicsState()

let png = rep.representation(using: .png, properties: [:])!
try! png.write(to: URL(fileURLWithPath: CommandLine.arguments[1]))
