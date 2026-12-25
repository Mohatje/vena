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
