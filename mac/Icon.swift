import AppKit
let dir = URL(fileURLWithPath:CommandLine.arguments[1])
for point in [16,32,128,256,512] {
    for scale in 1...2 {
        let size=point*scale
        let rep=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:size,pixelsHigh:size,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
        let ctx=NSGraphicsContext(bitmapImageRep:rep)!
        NSGraphicsContext.current=ctx
        ctx.cgContext.scaleBy(x:CGFloat(size)/1024,y:CGFloat(size)/1024)
        let shape=NSBezierPath(roundedRect:NSRect(x:92,y:92,width:840,height:840),xRadius:190,yRadius:190)
        NSGradient(starting:NSColor(white:0.2,alpha:1),ending:NSColor.black)!.draw(in:shape,angle:-80)
        let ring=NSBezierPath(ovalIn:NSRect(x:163,y:163,width:698,height:698))
        ring.lineWidth=25
        NSColor(srgbRed:1,green:0.56,blue:0.10,alpha:1).setStroke();ring.stroke()
        NSColor.white.setFill()
        for x in [396,628]{NSBezierPath(ovalIn:NSRect(x:x-80,y:432,width:160,height:160)).fill()}
        ctx.flushGraphics()
        let suffix = scale==2 ? "@2x" : ""
        try rep.representation(using:.png,properties:[:])!.write(to:dir.appendingPathComponent("icon_\(point)x\(point)\(suffix).png"))
    }
}
