"""Build the Windows host with queued uploads, solid fills and parallel startup.

Run after the frozen fetch. Change only a throwaway copy of the exact Blood
release. Retire each adaptation when the upstream host provides it.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import shutil
import subprocess
import tempfile

from blood_workspace import ROOT, stage

D3D12 = "82d0e082be137dcfa433aa33c618579ac51471d3f674eca9a313236d8f7d3a9f"


def adapt(root):
    host = root / "pkg/ui/win/d3d12_win.c"
    code = host.read_text(encoding="utf-8")
    if sha256(code.encode()).hexdigest() != D3D12:
        raise SystemExit("Unexpected Blood Direct3D host. Recheck the upload queue.")
    shutil.copyfile(root / "harepath/native/upload_win.h", host.with_name("upload_win.h"))

    def insert(marker, block, *, after=False):
        nonlocal code
        if code.count(marker) != 1:
            raise SystemExit("Missing or ambiguous Direct3D insertion point")
        code = code.replace(marker, marker + "\n" + block if after else block + "\n" + marker)

    insert("struct UiGpu {", "    struct HarepathTransfers *transfers;", after=True)
    insert("static void release_gpu_objects(UiGpu *g, bool skip_wait) {", '#include "upload_win.h"\n')
    insert("    if (!skip_wait) wait_gpu_idle(g);", "    harepath_drop_transfers(g);", after=True)
    insert("    ID3D12Resource *tex = NULL;\n    if (!upload_rgba_to_tex(g, rgba, w, h, w * 4u,",
           """    TexSlot *current = &g->images[slot - 1u];
    if (current->tex && current->w == w && current->h == h &&
        harepath_update_image(g, current->tex, rgba, w, h)) return g->device_lost ? 0u : slot;""")
    if (root / "harepath/native/opaque_win.h").is_file():
        shutil.copyfile(root / "harepath/native/opaque_win.h", host.with_name("opaque_win.h"))
        insert("struct UiGpu {", "    D3D12_CPU_DESCRIPTOR_HANDLE harepath_target;", after=True)
        insert("    uint32_t upload_cn = cn;", "    if (g->shared->is_warp) harepath_glyph_clips(g,gn,cn);")
        clear = "    ID3D12GraphicsCommandList_ClearRenderTargetView(g->cmd, rtv, clear_rgba, 0u, NULL);"
        if code.count(clear) != 1:
            raise SystemExit("Unexpected clear operation in the Direct3D host")
        code = code.replace(clear, "    g->harepath_target = rtv;\n    if (!harepath_full_clear(g,base_q,cn))\n    " + clear)
        insert("static void draw_quads(UiGpu *g, ID3D12GraphicsCommandList *cmd, uint32_t first, uint32_t count, uint32_t clip_cnt) {",
               '#include "opaque_win.h"\n')
        insert("        bool is_vib = (g->quads[i].kind == 1u);", """        D3D12_RECT rect;
        float color[4];
        if (harepath_opaque_rect(g, &g->quads[i], clip_cnt, &rect, color)) {
            harepath_clear_rect(g,cmd,&g->quads[i],rect,color);
            ++i;
            continue;
        }""")
        marker = "        while (j < end && (g->quads[j].kind == 1u) == is_vib) j++;"
        if code.count(marker) != 1:
            raise SystemExit("Unexpected quad batching in the Direct3D host")
        code = code.replace(marker, """        while (j < end && (g->quads[j].kind == 1u) == is_vib &&
               !harepath_opaque_rect(g, &g->quads[j], clip_cnt, &rect, color)) j++;""")
    # Keep adapter startup off the first frame on eligible DirectComposition
    # windows. Leave device recovery, DirectWrite and the shell to Blood.
    if (root / "harepath/native/launch_win.h").is_file():
        shutil.copyfile(root / "harepath/native/launch_win.h", host.with_name("launch_win.h"))
        insert("struct UiGpu {", """    struct HarepathStartup *startup;
    HANDLE retiring;
    bool preparing;""", after=True)
        insert("    return configure_targets(g);\n}\n\nUiGpu *ui_gpu_create(const UiWinSurface *surf, uint32_t width_pt, uint32_t height_pt, float scale) {",
               "    if (g->preparing) return true;")
        insert("UiGpu *ui_gpu_create(const UiWinSurface *surf, uint32_t width_pt, uint32_t height_pt, float scale) {",
               '#include "launch_win.h"\n')
        insert("    g->shared   = shared_acquire(g->surf.prefer_warp);", """    bool parallel = harepath_parallel_start(g);
    if (parallel) g->surf.prefer_warp = true;""")
        insert("    return g;\n}\n\nvoid ui_gpu_destroy(UiGpu *g) {",
               "    if (parallel) harepath_start_device(g);")
        insert("void ui_gpu_destroy(UiGpu *g) {\n    if (!g) return;",
               "    harepath_poll_device(g, true);", after=True)
        insert("    uint32_t ic_prefix = g->icon_run_prefix;", "    harepath_poll_device(g, false);")
        # Record successful creations and replacements, regardless of which
        # of the two upload paths succeeded.
        api = "uint32_t ui_gpu_upload_image(UiGpu *g, uint32_t image,"
        if code.count(api) != 1:
            raise SystemExit("Unexpected image upload function in the Direct3D host")
        code = code.replace(api, "static uint32_t harepath_upload(UiGpu *g, uint32_t image,")
        release = "void ui_gpu_release_image(UiGpu *g, uint32_t image) {"
        insert(release, """uint32_t ui_gpu_upload_image(UiGpu *g, uint32_t image, const uint8_t *rgba,
                             uint64_t len, uint32_t w, uint32_t h) {
    uint32_t slot = harepath_upload(g, image, rgba, len, w, h);
    if (slot) harepath_keep_image(g, slot, rgba, w, h);
    return slot;
}
""")
        insert(release, "    if (g) harepath_keep_image(g, image, NULL, 0, 0);", after=True)
    host.chmod(0o644)
    host.write_text(code, encoding="utf-8")


def build(source, output, video=False):
    with tempfile.TemporaryDirectory(dir=ROOT / "out", prefix="blood-win-") as tmp:
        root = Path(tmp)
        stage(root, source_root=source)
        adapt(root)
        if video:
            manifest = root / "harepath/package.blood"
            code = manifest.read_text(encoding="utf-8")
            flag = '"-DCOBJMACROS"'
            if code.count(flag) != 1:
                raise SystemExit("Unexpected Windows compiler flags")
            manifest.write_text(code.replace(flag, flag + ', "-DHAREPATH_VIDEO_PACK"'), encoding="utf-8")
        for args in (["pkg", "lock"], ["--all-errors", "check"]):
            subprocess.run(["blood", *args], cwd=root, check=True)
        if output is None:
            subprocess.run(["blood", "--frozen", "test", "harepath", "--release", "--timeout", "180"],
                           cwd=root, check=True)
        else:
            subprocess.run(["blood", "--frozen", "build", "harepath.main", "--release", "-o", "app.exe"],
                           cwd=root, check=True)
            shutil.copyfile(root / "app.exe", output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--test", action="store_true")
    mode.add_argument("--output", type=Path)
    parser.add_argument("--video", action="store_true", help="Load the optional private FFmpeg adapter")
    parser.add_argument("--source", type=Path, default=ROOT)
    options = parser.parse_args()
    build(options.source, options.output, options.video)
