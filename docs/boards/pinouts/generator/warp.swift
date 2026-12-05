// Board photo cutouts: perspective correction + background removal.
//
//   swift -O warp.swift photos.json [out-name ...]   (paths relative to docs/boards, the json's ../..)
//
// For every entry of photos.json (or only the named ones):
//  1. How board mm (as the board stands in the output) map to the source photo:
//     "points": [[mm x, mm y, photo x, photo y], ...], solder holes (and, if needed,
//     board edge points) measured in the photo, with their place on the 2.54 mm
//     grid. A homography is fitted through them by least squares (it prints the
//     rms error in photo px). "poly": n (3 or 4) adds a smooth polynomial
//     correction on top, for photos that are bent (lens, scanner, stitching).
//     Without "points": "corners", the 4 board corners in the photo, in pixels
//     (top-left origin), in the order top-left, top-right, bottom-right,
//     bottom-left OF THE OUTPUT; if "at" is given (4 points in board mm), the 4
//     photo points are those points instead of the corners.
//  2. "mm": board size [w, h] in mm as it will stand in the output, "pxmm": pixels
//     per mm, "pad": [left, top, right, bottom] mm kept around the board for parts
//     that stick out (USB socket, DC jack, headers). Every output pixel is mapped
//     to the photo (3x3 samples, bilinear), so x and y have the same scale (2.54 mm
//     pin pitch = 2.54 * pxmm px both ways) and output px = (mm + pad left/top) * pxmm.
//  3. The board is cut out with Vision's foreground mask
//     (VNGenerateForegroundInstanceMaskRequest): only the part touching the board
//     centre is kept and holes inside it are filled. "add" / "cut" are polygons in
//     board mm (origin at the board's top-left corner) added to / removed from the
//     mask, "clip" polygons limit it (board outline plus parts that stick out, for
//     shadows or a background of the board's colour); "mask": "poly" uses only the
//     "add" polygons (when Vision finds nothing, e.g. a board that fills the whole
//     photo; then the warped photo is saved as <out-name>.warped.png to draw them
//     on). "cut" (mounting holes) is applied last, after the hole filling.
//     A source photo that is already a cutout (transparent background) keeps its
//     own alpha ("cut" still applies).
//  4. Written as an RGBA PNG and reduced to 256 colors with alpha by pngq.js
//     (bun pngq.js), about 3x smaller.
//  It prints the pin pitch in px. Pixels outside the source photo are transparent.
import AppKit
import CoreImage
import Foundation
import ImageIO
import UniformTypeIdentifiers
import Vision

guard CommandLine.arguments.count > 1 else {
  print("usage: swift warp.swift photos.json [out-name ...]"); exit(1)
}
let here = URL(fileURLWithPath: CommandLine.arguments[1]).deletingLastPathComponent()
let boardsDir = here.appendingPathComponent("../..").standardized
let jsonURL = URL(fileURLWithPath: CommandLine.arguments[1])
let only = Set(CommandLine.arguments.dropFirst(2))
let entries = try! JSONSerialization.jsonObject(with: Data(contentsOf: jsonURL)) as! [String: [String: Any]]
let ctx = CIContext(options: [.workingColorSpace: NSNull()])

// Homography mapping the unit-free board rectangle to the photo: solves the 8x8 system.
func homography(_ from: [CGPoint], _ to: [CGPoint]) -> [Double] {
  var a = [[Double]](repeating: [Double](repeating: 0, count: 9), count: 8)
  for i in 0..<4 {
    let (x, y, u, v) = (Double(from[i].x), Double(from[i].y), Double(to[i].x), Double(to[i].y))
    a[2 * i] = [x, y, 1, 0, 0, 0, -u * x, -u * y, u]
    a[2 * i + 1] = [0, 0, 0, x, y, 1, -v * x, -v * y, v]
  }
  for c in 0..<8 {
    let p = (c..<8).max { abs(a[$0][c]) < abs(a[$1][c]) }!
    a.swapAt(c, p)
    for r in 0..<8 where r != c {
      let f = a[r][c] / a[c][c]
      for k in c..<9 { a[r][k] -= f * a[c][k] }
    }
  }
  return (0..<8).map { a[$0][8] / a[$0][$0] } + [1]
}
// Board mm -> source photo px: a homography, plus an optional smooth correction in photo px,
// a polynomial in the board mm (scaled to about -1..1 by mc, ms) with coefficients cu, cv.
struct SrcMap {
  var h: [Double], deg = 0, cu: [Double] = [], cv: [Double] = [], mc = (0.0, 0.0), ms = 1.0
  func callAsFunction(_ x: Double, _ y: Double) -> (Double, Double) {
    let w = h[6] * x + h[7] * y + h[8]
    var (u, v) = ((h[0] * x + h[1] * y + h[2]) / w, (h[3] * x + h[4] * y + h[5]) / w)
    if deg > 0 {
      let t = monomials((x - mc.0) / ms, (y - mc.1) / ms, deg)
      for k in 0..<t.count { u += cu[k] * t[k]; v += cv[k] * t[k] }
    }
    return (u, v)
  }
}
// x^i * y^j for 1 <= i + j <= deg (the constant is in the homography)
func monomials(_ x: Double, _ y: Double, _ deg: Int) -> [Double] {
  var t: [Double] = []
  for d in 1...deg { for j in 0...d { t.append(pow(x, Double(d - j)) * pow(y, Double(j))) } }
  return t
}
func solve(_ m: [[Double]], _ v: [Double]) -> [Double] {
  var a = m, b = v; let n = b.count
  for c in 0..<n {
    let p = (c..<n).max { abs(a[$0][c]) < abs(a[$1][c]) }!
    a.swapAt(c, p); b.swapAt(c, p)
    for r in 0..<n where r != c { let f = a[r][c] / a[c][c]; for k in c..<n { a[r][k] -= f * a[c][k] }; b[r] -= f * b[c] }
  }
  return (0..<n).map { b[$0] / a[$0][$0] }
}
// Least-squares map through many point pairs (board mm -> photo px): a homography (h33 = 1)
// on normalized coordinates, then Gauss-Newton on the pixel error. With deg > 0, the
// polynomial is then fitted to what is left (ridge least squares: terms the points cannot
// pin down, e.g. across two rows of holes, stay near 0).
func fitMap(_ pts: [[Double]], deg: Int) -> SrcMap {
  func norm(_ xs: [(Double, Double)]) -> (Double, Double, Double) {
    let n = Double(xs.count), cx = xs.map { $0.0 }.reduce(0, +) / n, cy = xs.map { $0.1 }.reduce(0, +) / n
    let d = xs.map { hypot($0.0 - cx, $0.1 - cy) }.reduce(0, +) / n
    return (cx, cy, sqrt(2) / d)
  }
  let (ax, ay, as_) = norm(pts.map { ($0[0], $0[1]) }), (bx, by, bs) = norm(pts.map { ($0[2], $0[3]) })
  // linear DLT in normalized space
  var m = [[Double]](repeating: [Double](repeating: 0, count: 8), count: 8), v = [Double](repeating: 0, count: 8)
  for q in pts {
    let (x, y, u, w) = ((q[0] - ax) * as_, (q[1] - ay) * as_, (q[2] - bx) * bs, (q[3] - by) * bs)
    for row in [([x, y, 1, 0, 0, 0, -u * x, -u * y], u), ([0, 0, 0, x, y, 1, -w * x, -w * y], w)] {
      for i in 0..<8 { v[i] += row.0[i] * row.1; for j in 0..<8 { m[i][j] += row.0[i] * row.0[j] } }
    }
  }
  var h = solve(m, v) + [1]
  // back to unnormalized: H = Tb^-1 * Hn * Ta
  let ta: [[Double]] = [[as_, 0, -as_ * ax], [0, as_, -as_ * ay], [0, 0, 1]]
  let tbi: [[Double]] = [[1 / bs, 0, bx], [0, 1 / bs, by], [0, 0, 1]]
  func mul(_ p: [[Double]], _ q: [[Double]]) -> [[Double]] { (0..<3).map { i in (0..<3).map { j in (0..<3).map { p[i][$0] * q[$0][j] }.reduce(0, +) } } }
  let hn: [[Double]] = [[h[0], h[1], h[2]], [h[3], h[4], h[5]], [h[6], h[7], 1]]
  let r = mul(mul(tbi, hn), ta)
  h = r.flatMap { $0 }.map { $0 / r[2][2] }
  // Gauss-Newton on the reprojection error (numeric Jacobian)
  func res(_ m: SrcMap) -> [Double] { pts.flatMap { q -> [Double] in let r = m(q[0], q[1]); return [r.0 - q[2], r.1 - q[3]] } }
  for _ in 0..<10 {
    let r0 = res(SrcMap(h: h))
    let jac = (0..<8).map { i -> [Double] in var g = h; let e = max(abs(h[i]) * 1e-7, 1e-12); g[i] += e; return zip(res(SrcMap(h: g)), r0).map { ($0 - $1) / e } }
    let jtj = (0..<8).map { i in (0..<8).map { j in zip(jac[i], jac[j]).map(*).reduce(0, +) } }
    let jtr = (0..<8).map { i in zip(jac[i], r0).map(*).reduce(0, +) }
    let d = solve(jtj, jtr)
    for i in 0..<8 { h[i] -= d[i] }
  }
  var map = SrcMap(h: h)
  func rms(_ m: SrcMap) -> Double { let e = res(m); return sqrt(e.map { $0 * $0 }.reduce(0, +) / Double(pts.count)) }
  var msg = String(format: "  fit through %d holes: rms %.2f px", pts.count, rms(map))
  if deg > 0 {
    let xs = pts.map { $0[0] }, ys = pts.map { $0[1] }, r = res(map)
    map.mc = ((xs.min()! + xs.max()!) / 2, (ys.min()! + ys.max()!) / 2)
    map.ms = max(xs.max()! - xs.min()!, ys.max()! - ys.min()!) / 2
    let a = pts.map { monomials(($0[0] - map.mc.0) / map.ms, ($0[1] - map.mc.1) / map.ms, deg) }
    let n = a[0].count
    var ata = (0..<n).map { i in (0..<n).map { j in a.map { $0[i] * $0[j] }.reduce(0, +) } }
    for i in 0..<n { ata[i][i] += 0.001 * Double(pts.count) }
    map.cu = solve(ata, (0..<n).map { i in (0..<a.count).map { -a[$0][i] * r[2 * $0] }.reduce(0, +) })
    map.cv = solve(ata, (0..<n).map { i in (0..<a.count).map { -a[$0][i] * r[2 * $0 + 1] }.reduce(0, +) })
    map.deg = deg
    msg += String(format: ", with degree %d correction: rms %.2f px", deg, rms(map))
  }
  print(msg)
  return map
}

func visionMask(_ cg: CGImage) -> [Float]? {
  let req = VNGenerateForegroundInstanceMaskRequest()
  let handler = VNImageRequestHandler(cgImage: cg)
  guard (try? handler.perform([req])) != nil, let r = req.results?.first,
        let pb = try? r.generateScaledMaskForImage(forInstances: r.allInstances, from: handler)
  else { return nil }
  CVPixelBufferLockBaseAddress(pb, .readOnly)
  defer { CVPixelBufferUnlockBaseAddress(pb, .readOnly) }
  let (w, h) = (CVPixelBufferGetWidth(pb), CVPixelBufferGetHeight(pb))
  let row = CVPixelBufferGetBytesPerRow(pb)
  let base = CVPixelBufferGetBaseAddress(pb)!
  let fmt = CVPixelBufferGetPixelFormatType(pb)
  var m = [Float](repeating: 0, count: w * h)
  for y in 0..<h {
    for x in 0..<w {
      if fmt == kCVPixelFormatType_OneComponent32Float {
        m[y * w + x] = base.load(fromByteOffset: y * row + x * 4, as: Float.self)
      } else {
        m[y * w + x] = Float(base.load(fromByteOffset: y * row + x, as: UInt8.self)) / 255
      }
    }
  }
  return m
}

// The alpha channel as a 0..1 mask, or nil if the image is opaque.
func alphaMask(_ cg: CGImage) -> [Float]? {
  let (w, h) = (cg.width, cg.height)
  var px = [UInt8](repeating: 0, count: w * h * 4)
  let c = CGContext(data: &px, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                    space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  c.draw(cg, in: CGRect(x: 0, y: 0, width: w, height: h))
  var m = [Float](repeating: 1, count: w * h), clear = 0
  for i in 0..<(w * h) { m[i] = Float(px[i * 4 + 3]) / 255; if px[i * 4 + 3] < 128 { clear += 1 } }
  return clear > w * h / 50 ? m : nil
}

// Rasterizes polygons (output pixel coordinates, top-left origin) into a 0/1 mask.
func polyMask(_ polys: [[CGPoint]], _ w: Int, _ h: Int) -> [Float] {
  var buf = [UInt8](repeating: 0, count: w * h)
  let cs = CGColorSpaceCreateDeviceGray()
  buf.withUnsafeMutableBytes { p in
    let c = CGContext(data: p.baseAddress, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w,
                      space: cs, bitmapInfo: CGImageAlphaInfo.none.rawValue)!
    c.translateBy(x: 0, y: CGFloat(h)); c.scaleBy(x: 1, y: -1)
    c.setFillColor(gray: 1, alpha: 1)
    for poly in polys { c.addLines(between: poly); c.closePath(); c.fillPath() } // each alone: winding cannot cut holes
  }
  return buf.map { Float($0) / 255 }
}

// Keeps the connected part that contains (cx, cy) and fills its holes.
func cleanup(_ m: [Float], _ w: Int, _ h: Int, _ cx: Int, _ cy: Int) -> [Float] {
  var fg = m.map { $0 > 0.5 }
  var keep = [Bool](repeating: false, count: w * h)
  var stack = [cy * w + cx]
  if fg[stack[0]] { keep[stack[0]] = true } else { stack = [] }
  while let i = stack.popLast() {
    let (x, y) = (i % w, i / w)
    for (nx, ny) in [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
    where nx >= 0 && ny >= 0 && nx < w && ny < h && fg[ny * w + nx] && !keep[ny * w + nx] {
      keep[ny * w + nx] = true; stack.append(ny * w + nx)
    }
  }
  fg = keep
  var outside = [Bool](repeating: false, count: w * h) // background reachable from the border
  stack = []
  for x in 0..<w { stack += [x, (h - 1) * w + x] }
  for y in 0..<h { stack += [y * w, y * w + w - 1] }
  stack = stack.filter { !fg[$0] }
  for i in stack { outside[i] = true }
  while let i = stack.popLast() {
    let (x, y) = (i % w, i / w)
    for (nx, ny) in [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
    where nx >= 0 && ny >= 0 && nx < w && ny < h && !fg[ny * w + nx] && !outside[ny * w + nx] {
      outside[ny * w + nx] = true; stack.append(ny * w + nx)
    }
  }
  // solid inside; pixels next to the background keep Vision's soft alpha
  return (0..<(w * h)).map { i in
    if outside[i] { return 0 }
    let (x, y) = (i % w, i / w)
    let edge = [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
      .contains { $0.0 < 0 || $0.1 < 0 || $0.0 >= w || $0.1 >= h || outside[$0.1 * w + $0.0] }
    return edge ? m[i] : 1
  }
}

var written: [String] = []
for (name, e) in entries.sorted(by: { $0.key < $1.key }) {
  if !only.isEmpty && !only.contains(name) { continue }
  let srcPath = e["src"] as! String
  guard let img = CIImage(contentsOf: boardsDir.appendingPathComponent(srcPath),
                          options: [.applyOrientationProperty: true]) else {
    print("\(name): cannot read \(srcPath)"); continue
  }
  let ih = img.extent.height
  let corners = (e["corners"] as? [[Double]] ?? []).map { CGPoint(x: $0[0], y: $0[1]) }
  let pts = e["points"] as? [[Double]]
  guard let mm = e["mm"] as? [Double], mm.count == 2, let pxmm = e["pxmm"] as? Double else {
    print("\(name): needs \"mm\": [w, h] and \"pxmm\""); continue
  }
  if let p = pts {
    let xs = p.map { $0[0] }, ys = p.map { $0[1] }
    guard p.count >= 4, p.allSatisfy({ $0.count == 4 }), xs.max()! - xs.min()! > 1, ys.max()! - ys.min()! > 1 else {
      print("\(name): \"points\" needs at least 4 [mm x, mm y, photo x, photo y] spread in both directions (2 header rows)"); continue
    }
  } else if corners.count != 4 {
    print("\(name): needs \"points\" or 4 \"corners\""); continue
  }
  let pad = e["pad"] as? [Double] ?? [0, 0, 0, 0]
  let (bw, bh) = (mm[0], mm[1])
  let rect = [CGPoint(x: 0, y: 0), CGPoint(x: bw, y: 0), CGPoint(x: bw, y: bh), CGPoint(x: 0, y: bh)]
  let at = (e["at"] as? [[Double]])?.map { CGPoint(x: $0[0], y: $0[1]) } ?? rect
  let iw = Double(img.extent.width), ihd = Double(ih)
  let toSrc = pts.map { fitMap($0, deg: e["poly"] as? Int ?? 0) } ?? SrcMap(h: homography(at, corners))
  guard (toSrc.h + toSrc.cu + toSrc.cv).allSatisfy({ $0.isFinite }) else {
    print("\(name): the fit failed (points on one line?)"); continue
  }
  let (x0, y0, x1, y1) = (-pad[0], -pad[1], bw + pad[2], bh + pad[3])
  let (w, h) = (Int(((x1 - x0) * pxmm).rounded()), Int(((y1 - y0) * pxmm).rounded()))
  let cs = CGColorSpace(name: CGColorSpace.sRGB)!
  // source photo as premultiplied RGBA, row 0 at the top
  let src = ctx.createCGImage(img, from: img.extent, format: .RGBA8, colorSpace: cs)!
  let (sw, sh) = (src.width, src.height)
  var sp = [UInt8](repeating: 0, count: sw * sh * 4)
  sp.withUnsafeMutableBytes { p in
    CGContext(data: p.baseAddress, width: sw, height: sh, bitsPerComponent: 8, bytesPerRow: sw * 4, space: cs,
              bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!.draw(src, in: CGRect(x: 0, y: 0, width: sw, height: sh))
  }
  // every output pixel: 3x3 samples, each board mm -> photo px, bilinear (edge pixels repeat outside)
  var px = [UInt8](repeating: 0, count: w * h * 4), inside = [Float](repeating: 0, count: w * h)
  let ss = 3
  for j in 0..<h {
    for i in 0..<w {
      var acc: [Float] = [0, 0, 0, 0]
      for sj in 0..<ss {
        for si in 0..<ss {
          let mx: Double = x0 + (Double(i) + (Double(si) + 0.5) / Double(ss)) / pxmm
          let my: Double = y0 + (Double(j) + (Double(sj) + 0.5) / Double(ss)) / pxmm
          let (u, v) = toSrc(mx, my)
          let fx = min(max(u - 0.5, 0), Double(sw - 1)), fy = min(max(v - 0.5, 0), Double(sh - 1))
          let (ax, ay) = (Int(fx), Int(fy)), (bx, by) = (min(Int(fx) + 1, sw - 1), min(Int(fy) + 1, sh - 1))
          let (tx, ty) = (Float(fx - Double(ax)), Float(fy - Double(ay)))
          for k in 0..<4 {
            let p00: Float = Float(sp[(ay * sw + ax) * 4 + k]), p01: Float = Float(sp[(ay * sw + bx) * 4 + k])
            let p10: Float = Float(sp[(by * sw + ax) * 4 + k]), p11: Float = Float(sp[(by * sw + bx) * 4 + k])
            let top: Float = p00 + (p01 - p00) * tx, bot: Float = p10 + (p11 - p10) * tx
            acc[k] += top + (bot - top) * ty
          }
        }
      }
      for k in 0..<4 { px[(j * w + i) * 4 + k] = UInt8((acc[k] / Float(ss * ss)).rounded()) }
      // outside the source photo is always transparent
      let cx: Double = x0 + (Double(i) + 0.5) / pxmm, cy: Double = y0 + (Double(j) + 0.5) / pxmm
      let (u, v) = toSrc(cx, cy)
      inside[j * w + i] = u >= 0 && v >= 0 && u <= iw && v <= ihd ? 1 : 0
    }
  }
  let cg = CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4, space: cs,
                   bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue),
                   provider: CGDataProvider(data: Data(px) as CFData)!, decode: nil, shouldInterpolate: false,
                   intent: .defaultIntent)!

  // mask
  let toPx = { (p: [Double]) in CGPoint(x: (p[0] - x0) * pxmm, y: (p[1] - y0) * pxmm) }
  let polys = { (k: String) in (e[k] as? [[[Double]]] ?? []).map { $0.map(toPx) } }
  var mask: [Float]
  if e["mask"] as? String == "poly" {
    // (a photo's own alpha stays in the pixels too)
    mask = polyMask(polys("add"), w, h)
    let cut = polyMask(polys("cut"), w, h)
    for i in 0..<(w * h) { mask[i] = min(mask[i], 1 - cut[i]) }
  } else if alphaMask(cg) != nil {
    // a cutout already (transparent background): the pixels carry its alpha, only "cut" applies
    print("\(name): the photo has its own transparency: using it (\"add\" / \"clip\" ignored)")
    let cut = polyMask(polys("cut"), w, h)
    mask = (0..<(w * h)).map { 1 - cut[$0] }
  } else {
    guard let vm = visionMask(cg) else {
      print("\(name): Vision found nothing; warped image saved as \(name).warped.png (use \"mask\": \"poly\")")
      let u = URL(fileURLWithPath: ProcessInfo.processInfo.environment["WARP_OUT"] ?? boardsDir.path)
        .appendingPathComponent(name + ".warped.png")
      if let d = CGImageDestinationCreateWithURL(u as CFURL, UTType.png.identifier as CFString, 1, nil) {
        CGImageDestinationAddImage(d, cg, nil); CGImageDestinationFinalize(d)
      }
      continue
    }
    mask = vm
    let add = polyMask(polys("add"), w, h), cut = polyMask(polys("cut"), w, h)
    let clip = e["clip"] == nil ? [Float](repeating: 1, count: w * h) : polyMask(polys("clip"), w, h)
    for i in 0..<(w * h) { mask[i] = min(max(mask[i], add[i]), 1 - cut[i], clip[i]) }
    mask = cleanup(mask, w, h, Int(((bw / 2) - x0) * pxmm), Int(((bh / 2) - y0) * pxmm))
    for i in 0..<(w * h) { mask[i] = min(mask[i], 1 - cut[i]) } // holes stay cut after the fill
    if !mask.contains(where: { $0 > 0.5 }) { print("\(name): empty cutout: the board centre is not in Vision's mask (use \"add\" or \"mask\": \"poly\")") }
  }
  // compose RGBA (premultiplied for CGImage)
  for i in 0..<(w * h) {
    let a = min(mask[i], inside[i])
    for k in 0..<4 { px[i * 4 + k] = UInt8((Float(px[i * 4 + k]) * a).rounded()) }
  }
  let provider = CGDataProvider(data: Data(px) as CFData)!
  let res = CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4, space: cs,
                    bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue),
                    provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
  let dst = URL(fileURLWithPath: ProcessInfo.processInfo.environment["WARP_OUT"] ?? boardsDir.path)
    .appendingPathComponent(name)
  try? FileManager.default.createDirectory(at: dst.deletingLastPathComponent(), withIntermediateDirectories: true)
  let d = CGImageDestinationCreateWithURL(dst as CFURL, UTType.png.identifier as CFString, 1, nil)!
  CGImageDestinationAddImage(d, res, nil)
  CGImageDestinationFinalize(d)
  print("\(name): \(w)x\(h), pitch 2.54 mm = \(String(format: "%.1f", 2.54 * pxmm)) px")
  written.append(dst.path)
}
if !written.isEmpty {
  let q = Process()
  q.executableURL = URL(fileURLWithPath: "/usr/bin/env")
  q.arguments = ["bun", here.appendingPathComponent("pngq.js").path] + written
  do {
    try q.run(); q.waitUntilExit()
    if q.terminationStatus != 0 { print("pngq.js failed (exit \(q.terminationStatus)): the outputs are not reduced") }
  } catch { print("bun not found: run bun pngq.js on the outputs") }
}
