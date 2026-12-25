"""Instrument the media scroll path in a temporary build only."""


def instrument(main, interval_ms):
    stats = main.with_name("media_timing.blood")
    source = stats.read_text(encoding="utf-8")
    fields = """struct MediaSample {
    shown_on_input:u64 = 0
    shown_before_next:u64 = 0
    opportunities:u64 = 0
    began_scroll:u64 = 0"""
    source = source.replace("struct MediaSample {",fields)
    source = source.replace("        t.media.phase=4\n", """        t.media.phase=4
        t.media.began_scroll=std.perf.now_ns()
""")
    boundary = "    if t.media.phase==4 && t.media.frames.len()<120 {"
    assert source.count(boundary)==1
    source = source.replace(boundary, """    if phase==4 {
        t.media.opportunities+=g.visible
        for row in g.rows[0] {t.media.shown_on_input+=row.drawn}
        t.media.phase=6
    }
    if t.media.phase==6 {
        if std.perf.now_ns()<t.key_begin+INTERVAL_NS {return 0}
        for row in g.rows[0] {t.media.shown_before_next+=row.drawn}
        t.media.phase=4
        if t.media.frames.len()==120 {
            let elapsed=(std.perf.now_ns()-t.media.began_scroll)/1000
            std.sys.Stdio.eprintln("motion_us=$elapsed opportunities=${t.media.opportunities} at_input=${t.media.shown_on_input} before_next=${t.media.shown_before_next}")
        }
    }
""".replace("INTERVAL_NS",str(interval_ms*1_000_000))+boundary)
    stats.write_text(source,encoding="utf-8")
    # Use the normal poll and render loop while waiting for the next input.
    code = main.read_text(encoding="utf-8")
    boundary = "let wait: u64 = if "
    assert code.count(boundary)==1
    main.write_text(code.replace(boundary,"let wait: u64 = if stats.media.phase==6 {1} else if "),encoding="utf-8")


def instrument_fill(main):
    """Time visible milestones in a diagnostic build. Stop before the scroll test."""
    stats = main.with_name("media_timing.blood")
    source = stats.read_text(encoding="utf-8")
    boundary = "    let phase=t.media.phase"
    assert source.count(boundary)==1
    # The first partial listing can contain fewer than 675 entries at 4K.
    # Always use the final on-screen capacity. These fixtures fill the screen.
    code = """    let n=s.visible_rows()
    if n==0 {return 3}
    let targets=[1u64,(n+3)/4,(n+1)/2,(3*n+3)/4,(9*n+9)/10]
    let end=t.media.frames.len()
    while end<5 && g.drawn>=targets[end] {end+=1}
    let complete=s.active().pending.id==0 && g.ready() && g.visible==n
    if end==t.media.frames.len() && !complete {return 0}
    if !readback(mut t,sh) {return 3}
    let elapsed=(std.perf.now_ns()-t.begin)/1000
    while t.media.frames.len()<end {t.media.frames.push(elapsed)}
    if !complete {return 0}
    if g.failed!=0 || g.drawn!=n || end!=5 {return 3}
    let v=t.media.frames
    std.sys.Stdio.eprintln("cell_counts=${g.visible} assembled=${g.drawn} entries=${s.active().rows.len()} fill_first_us=${v[0]} fill25_us=${v[1]} fill50_us=${v[2]} fill75_us=${v[3]} fill90_us=${v[4]} fill100_us=$elapsed")
    2
}
"""
    source = source.split(boundary)[0] + code
    # Keep the original application call site and the diagnostic signature.
    source = source.replace("mut scene:ui.Scene<Msg>", "mut _scene:ui.Scene<Msg>")
    stats.write_text(source,encoding="utf-8")


def instrument_stages(main, *, readback=True):
    """Split the unchanged wheel test at CPU, submit and readback boundaries.

    'submit' omits the intermediate scroll fences only. The initial viewport,
    cache revisit and settled final viewport still require a pixel readback.
    Neither probe changes the release app.
    """
    def patch(path, pairs):
        code = path.read_text(encoding="utf-8")
        for marker, replacement in pairs:
            assert code.count(marker)==1, marker
            code = code.replace(marker, replacement)
        path.write_text(code, encoding="utf-8")

    patch(main.with_name("thumbnails.blood"), [
        ("struct Gallery {", """struct Gallery {
    plan_us:u64 = 0
    label_us:u64 = 0
    send_us:u64 = 0
    image_us:u64 = 0
    pixels_us:u64 = 0"""),
        ("    let signature=artwork_signature(mut s)", """    let art0=std.perf.now_ns()
    s.gallery.plan_us=0
    s.gallery.label_us=0
    s.gallery.send_us=0
    s.gallery.pixels_us=0
    s.gallery.image_us=0
    let signature=artwork_signature(mut s)"""),
        ("        plan.prepare_labels(s,sh)", """        let art1=std.perf.now_ns()
        plan.prepare_labels(s,sh)
        plan.plan_us=(art1-art0)/1000
        plan.label_us=(std.perf.now_ns()-art1)/1000"""),
        ("    if compose(mut s.gallery,mut sh)", """    s.gallery.send_us=((std.perf.now_ns()-art0)/1000).saturating_sub(s.gallery.plan_us+s.gallery.label_us)
    if compose(mut s.gallery,mut sh)"""),
        ("                let pixels=strip_pixels(g,band)", """                let pix_start=std.perf.now_ns()
                let pixels=strip_pixels(g,band)
                let gpu_start=std.perf.now_ns()
                g.pixels_us+=(gpu_start-pix_start)/1000"""),
        ("                if id.is_none() {", """                g.image_us+=(std.perf.now_ns()-gpu_start)/1000
                if id.is_none() {"""),
    ])
    batches = main.with_name("row_pack.blood")
    if batches.exists():
        patch(batches, [
            ("    let stride=first.width", """    let pix_start=std.perf.now_ns()
    let stride=first.width"""),
            ("    let id=sh.replace_image(old,", """    let gpu_start=std.perf.now_ns()
    g.pixels_us+=(gpu_start-pix_start)/1000
    let id=sh.replace_image(old,"""),
            ("    if id.is_none() {", """    g.image_us+=(std.perf.now_ns()-gpu_start)/1000
    if id.is_none() {"""),
        ])
    patch(main, [
        ("        if thumbnails(mut s,mut sh,q)", """        let before_art=std.perf.now_ns()
        if thumbnails(mut s,mut sh,q)"""),
        ("        let k = render_frame(mut s,mut sh,mut scene)", """        let before_layout=std.perf.now_ns()
        let k = render_frame(mut s,mut sh,mut scene)
        let before_submit=std.perf.now_ns()"""),
        ("            let step=sample_frame(mut stats,mut s,sh,mut scene)", """            let submitted=std.perf.now_ns()
            if stats.media.phase==4 {
                stats.media.input=(before_art-stats.key_begin)/1000
                stats.media.art=(before_layout-before_art)/1000
                stats.media.layout=(before_submit-before_layout)/1000
                stats.media.present=(submitted-before_submit)/1000
            }
            let step=sample_frame(mut stats,mut s,sh,mut scene)"""),
    ])
    fence = "if !readback(mut t,sh) {return 3}" if readback else ""
    patch(main.with_name("media_timing.blood"), [
        ("struct MediaSample {", """struct MediaSample {
    input:u64 = 0
    art:u64 = 0
    layout:u64 = 0
    present:u64 = 0"""),
        ("    if phase==4 {\n        if !readback(mut t,sh) {return 3}",
         "    if phase==4 {\n        let fence=std.perf.now_ns()\n        "+fence),
        ("        t.media.frames.push(us)", """        let wait=(std.perf.now_ns()-fence)/1000
        std.sys.Stdio.eprintln("stage ${t.media.input} ${t.media.art} ${t.media.layout} ${t.media.present} $wait $us ${s.gallery.drawn} ${s.gallery.uploads} ${s.gallery.decoded} ${s.gallery.plan_us} ${s.gallery.label_us} ${s.gallery.send_us} ${s.gallery.pixels_us} ${s.gallery.image_us}")
        t.media.frames.push(us)"""),
    ])
    if readback:
        # Measure the Details list separately. Accumulate all 120 samples
        # in memory so per-frame logging cannot stall the measured loop.
        patch(main, [
            ("            if stats.media.phase==4 {", """            if stats.scroll && stats.key_begin!=0 {
                stats.media.input+=(before_art-stats.key_begin)/1000
                stats.media.art+=(before_layout-before_art)/1000
                stats.media.layout+=(before_submit-before_layout)/1000
                stats.media.present+=(submitted-before_submit)/1000
            }
            if stats.media.phase==4 {"""),
        ])
        patch(main.with_name("timing.blood"), [
            ("    scroll:bool = false", """    scroll:bool = false
    fence_us:u64 = 0"""),
            ("            let length=(std.perf.now_ns()-stats.key_begin)/1000", """            stats.fence_us+=(std.perf.now_ns()-fence)/1000
            let length=(std.perf.now_ns()-stats.key_begin)/1000"""),
            ("        if stats.key_begin!=0 {\n            if !readback", """        if stats.key_begin!=0 {
            let fence=std.perf.now_ns()
            if !readback"""),
            ("            if s.active().top!=360", """            std.sys.Stdio.eprintln("input_us=${stats.media.input} art_us=${stats.media.art} layout_us=${stats.media.layout} present_us=${stats.media.present} fence_us=${stats.fence_us}")
            if s.active().top!=360"""),
        ])
