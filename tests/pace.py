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
