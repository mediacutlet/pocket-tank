#!/usr/bin/env python3
"""make_ota_manifest.py - the over-the-air release: the signed image renamed
by its release, and the small manifest the tank fetches (docs/OTA.md,
common/update.h update_manifest_t; the tank parses it in
firmware/main/net_port_esp.c).

  tools/make_ota_manifest.py --base-url https://github.com/mediacutlet/pocket-tank/releases/download/v0.3.0 --out ota/
      -> ota/pocket_tank-v0.3.0-amoled18.bin  (a copy of the build's signed image)
         ota/latest-amoled18.json

One run per board (2026-10-02: 0.3.0 ships three - docs/BOARDS.md). (0.4.5) The big screens
too, from their RADIO builds: latest-p4home101.json, latest-tab5.json, latest-p4lcd8.json,
latest-p4lcd7.json (an image without the radio is refused: pt_boards.py big_board_of_image). The
board is read from the image's own marker (tools/pt_boards.py), never from
a flag, and names both files; a tank fetches latest-<its board>.json and
refuses a manifest or an image for another board.

  --note "One plain line for the offer page"   (default: the annotated tag's
         first line, else "A new version of the tank")
  --min-from 0.2.0     the oldest release this one can update from
  --model-url URL      phase two: the model is offered over the air

The manifest, by field: release "0.3.0" and release_num (PT_RELEASE_NUM's
encoding), board (the image's marker), build (the image's own build id, which must
name this tree's HEAD: build_problem), min_from, app {url, size, sha256},
note, needs_cable, model {version, size[, url]}. The tank offers the update
only when release_num is higher than its own, and says "needs the cable"
when needs_cable is set, when min_from is above its release, or when the
model's version is not the one it carries (until phase two).

The build must be SIGNED (tools/ota_key.sh; the tank refuses anything else)
and its common/version.h must agree with the model file (model_trailer.py
--check runs first). Refuses an unsigned image, and (0.4.5) one whose signature does not
verify or was made with any key but the project's (pt_boards.py PROJECT_KEY_DIGEST)."""
import argparse, hashlib, json, os, re, subprocess, sys
import urllib.request
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pt_boards import (BIG_IDS, big_board_of_image, board_of_image, build_of_image, check_project_signature, check_release_image,
                       marker_of_image, refuse_bench_image)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def version_h():
    src = open(os.path.join(ROOT, "common", "version.h")).read()
    g = lambda k: re.search(rf'#define {k}\s+"([^"]+)"', src).group(1)
    rel, stage, tag = g("PT_RELEASE"), g("PT_RELEASE_STAGE"), g("PT_MODEL_TAG")
    ln = int(re.search(r'#define PT_MODEL_LEN\s+(\d+)u?', src).group(1))
    return rel, stage, tag, ln

def release_num(s):
    # four bytes, major.minor.patch.hotfix (common/version.h PT_RELEASE_NUM, 2026-10-21;
    # three bytes until 0.3.8 - every four-byte number is larger than every old one)
    a, b, c, d = (list(map(int, s.split("."))) + [0, 0, 0, 0])[:4]
    return (a << 24) | (b << 16) | (c << 8) | d

def git(*args):
    try: return subprocess.check_output(["git", "-C", ROOT, *args], stderr=subprocess.DEVNULL, text=True).strip()
    except Exception: return ""

def is_signed(path):
    """an ESP-IDF secure-boot-v2 signature block sits in the image's last 4 KB sector: magic 0xE7"""
    with open(path, "rb") as f:
        f.seek(-4096, os.SEEK_END); blk = f.read(4096)
    return len(blk) == 4096 and blk[0] == 0xE7 and blk[1] == 0x02

# THE BUILD ID (0.4.5 audit): the manifest's release and build come from THIS checkout (common/version.h, git), the image
# from --build-dir. An image built from another commit would be published under this tree's release: a tank that already
# runs it is offered it forever, or one that runs this tree's build is never offered the real one. So the image's own
# build id (esp_app_desc_t.version, firmware/CMakeLists.txt: `git describe --always --dirty --exclude=*`, or
# tools/crew_release.py's "<commit>-early<n>") must name this tree's HEAD. No bypass: tools/wifiupd_bench.py writes its
# own manifests and never runs this tool.
BUILD_ID = re.compile(r"([0-9a-f]{7,40})(-dirty|-early\d+)?")

def build_problem(image_id, tree_id, head):
    """None when the image's build id names this tree's HEAD (the same commit, the same -dirty state; an early build's
    "<commit>-early<n>" whatever the state, as crew_release.py renumbers version.h before it builds); else why not.
    tree_id: this tree's `git describe --always --dirty --exclude=*`; head: its full HEAD hash"""
    if not tree_id or not head:
        return "this tree is not a git checkout: the image's build id cannot be held to its HEAD"
    m, t = BUILD_ID.fullmatch(image_id or ""), BUILD_ID.fullmatch(tree_id)
    if not m or not t:
        return f"the image's build id {image_id!r} (or the tree's {tree_id!r}) is not a commit id"
    if not head.startswith(m.group(1)):
        return (f"the image was built from {image_id}, this tree's HEAD is {tree_id}: its manifest would carry this tree's "
                f"release and build for another build - run this from the tree the image was built from, or rebuild")
    early = (m.group(2) or "").startswith("-early")
    if not early and (m.group(2) or "") != (t.group(2) or ""):
        return (f"the image is build {image_id}, this tree is {tree_id}: built {'with' if m.group(2) else 'without'} "
                f"uncommitted changes the tree {'has not' if m.group(2) else 'has'} - commit (or stash) and rebuild")
    return None

# THE RADIO CHIP'S RELAY (0.4.5, the safety review of wifiupd-045): an update over Wi-Fi never carries the C6's relay - the
# download takes the stage's slot, and the relay already in the C6 stays. So a big-screen release whose relay is not the
# previous release's must not go over Wi-Fi as a plain update: its manifest says needs_cable (the install page writes the
# app AND the new stage). Each big-screen manifest records its relay ("relay": version and the image's SHA-256, the stage
# header's own sum); the next release compares.
FIRST_WIFI_RELEASE = "0.4.5"                       # the big screens' first release with Wi-Fi manifests: --first-wifi-release only for it

def relay_of(c6_path):
    """the relay staged with this release: its version and SHA-256 - and it must be the build its version is pinned to
    (firmware-c6/relay-builds.txt: a second build of a version would be written into every C6)"""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import c6_stage_header
    img = open(c6_path, "rb").read()
    v = c6_stage_header.image_relay_version(img)
    if v is None:
        sys.exit(f"{c6_path}: not our relay (no relay-v<N> version in its app description)")
    why = c6_stage_header.pin_check(img)
    if why:
        sys.exit(f"{c6_path}: {why}")
    return {"version": v, "sha256": hashlib.sha256(img).hexdigest()}

def relay_plan(prev, cur, needs_cable, first):
    """(why not, None) or (None, relay_since): the release where this relay first shipped. cur: {board, release, relay}.
    prev: the previous release's manifest for this board (a dict) or None.
    THE SKIPPED RELEASE (the blind review): the relay's first release is carried forward while the relay stays, and min_from
    is raised to it (main), so a tank that skipped the release with the new relay is told NEEDS THE CABLE, never offered a
    plain update onto the old relay"""
    rel = cur["release"]
    if first:
        if release_num(rel) > release_num(FIRST_WIFI_RELEASE):
            return f"--first-wifi-release is for {FIRST_WIFI_RELEASE} alone (this is {rel}): give --previous", None
        if prev is not None:
            return "--first-wifi-release given, but a previous manifest too", None
        return None, rel
    if prev is None:
        return "a big screen's manifest needs --previous <the last release's latest-<board>.json> (or --first-wifi-release)", None
    if prev.get("board") != cur["board"]:
        return f"--previous is for {prev.get('board')}, this is {cur['board']}", None
    pn = prev.get("release_num") or release_num(str(prev.get("release", "0")))
    if pn >= release_num(rel):
        return f"--previous is release {prev.get('release')}, not older than this one ({rel})", None
    pr = prev.get("relay")
    same = isinstance(pr, dict) and pr.get("version") == cur["relay"]["version"] and pr.get("sha256") == cur["relay"]["sha256"]
    if same:
        since = pr.get("since")
        if not since:
            return "the previous manifest records its relay but not since when: give --needs-cable", None
        return None, since
    if not needs_cable:
        was = f"v{pr.get('version')} {str(pr.get('sha256'))[:12]}" if isinstance(pr, dict) else "not recorded"
        now = f"v{cur['relay']['version']} {cur['relay']['sha256'][:12]}"
        return (f"the radio chip's relay changed ({was} -> {now}): over Wi-Fi the new relay would not arrive - "
                f"give --needs-cable (the install page writes it)"), None
    return None, rel

def min_from_for(min_from, since):
    """min_from raised to the relay's first release: a tank older than it has the old relay, and only the cable brings the
    new one (update.c shows NEEDS THE CABLE for min_from above the tank's release)"""
    return since if release_num(since) > release_num(min_from) else min_from

def main():
    a = argparse.ArgumentParser()
    a.add_argument("--build-dir", default=os.path.expanduser("~/.cache/pocket-tank/fw-build") if os.path.isdir(os.path.expanduser("~/.cache/pocket-tank/fw-build")) else os.path.join(ROOT, "firmware", "build"))
    a.add_argument("--base-url", required=True, help="where the .bin will be served from (no trailing slash)")
    a.add_argument("--out", default=os.path.join(ROOT, "ota"))
    a.add_argument("--note", default=None)
    a.add_argument("--min-from", default="0.2.0")
    a.add_argument("--model-url", default=None)
    a.add_argument("--needs-cable", action="store_true")
    a.add_argument("--c6", help="(the big screens) the relay staged with this release: tools/build_c6.sh's pocket_tank_c6.bin")
    a.add_argument("--previous", help="(the big screens) the previous release's latest-<board>.json: a path or an https URL")
    a.add_argument("--first-wifi-release", action="store_true", help="(the big screens) no earlier release had their Wi-Fi manifests")
    a = a.parse_args()
    rel, stage, tag, model_len = version_h()
    img = os.path.join(a.build_dir, "pocket_tank.bin")
    if not os.path.isfile(img): sys.exit(f"no {img}")
    refuse_bench_image(img)
    if not is_signed(img): sys.exit(f"{img} carries no signature block - the build must sign (tools/ota_key.sh, CONFIG_SECURE_BOOT_BUILD_SIGNED_BINARIES)")
    check_project_signature(img)                 # (0.4.5 audit) the signature verifies, and with the PROJECT's key (pt_boards.py)
    mk = marker_of_image(img)
    if mk and mk[0] in BIG_IDS:                  # (0.4.5) a big screen: its RADIO image only (pt_boards.py BIG_BOARDS); the S3's
        board = big_board_of_image(img)          # I2C driver check does not apply (the P4 is ESP-IDF 5.5, never the patched driver)
    else:
        board = board_of_image(img)
        check_release_image(img)                 # (0.4.4: no bench build, no stock I2C driver)
    build = build_of_image(img)                  # (0.4.5 audit) the image's own build id must be this tree's HEAD's
    why = build_problem(build, git("describe", "--always", "--dirty", "--exclude=*"), git("rev-parse", "HEAD"))
    if why:
        sys.exit(f"{img}: {why}")
    relay = None
    if mk and mk[0] in BIG_IDS:                  # (0.4.5) the relay: recorded, and held against the previous release's
        if not a.c6:
            sys.exit("a big screen's manifest needs --c6 (the relay staged with this release)")
        relay = relay_of(a.c6)
        prev = None
        if a.previous:
            src = a.previous
            prev = json.load(urllib.request.urlopen(src)) if src.startswith("https://") else json.load(open(src))
        why, since = relay_plan(prev, {"board": board, "release": rel, "relay": relay}, a.needs_cable, a.first_wifi_release)
        if why:
            sys.exit(f"{img}: {why}")
        relay["since"] = since
        m = min_from_for(a.min_from, since)
        if m != a.min_from:
            print(f"ota: min_from {a.min_from} -> {m} (the relay {relay['version']} first shipped in {since})")
            a.min_from = m
    # (0.4.5) the model's check after the image's own (a wrong image stops first, whatever the model)
    subprocess.run([sys.executable, os.path.join(ROOT, "tools", "model_trailer.py"), "--check", "--build-dir", a.build_dir,
                    "--out", os.devnull], check=True)   # the check alone: CI's build dirs are root-owned (the IDF action's docker), nothing may be written there
    data = open(img, "rb").read()
    name = f"pocket_tank-v{rel}-{board}.bin"
    os.makedirs(a.out, exist_ok=True)
    open(os.path.join(a.out, name), "wb").write(data)
    note = a.note
    if not note:
        msg = git("tag", "-l", "--format=%(contents:subject)", f"v{rel}")
        note = msg.strip() or "A new version of the tank"
    note = note[:70]
    m = {
        "release": rel, "release_num": release_num(rel), "stage": stage, "board": board,
        "build": build,                          # the image's own id (held to this tree's HEAD above)
        "min_from": a.min_from,
        "app": {"url": f"{a.base_url}/{name}", "size": len(data), "sha256": hashlib.sha256(data).hexdigest()},
        "note": note,
        "needs_cable": bool(a.needs_cable),
        "model": {"version": tag, "size": model_len, **({"url": a.model_url} if a.model_url else {})},
        **({"relay": relay} if relay else {}),
    }
    manifest = f"latest-{board}.json"
    json.dump(m, open(os.path.join(a.out, manifest), "w"), indent=2)
    print(f"ota: {a.out}/{name} ({len(data):,} B, signed) + {manifest} -> release {rel} {stage} for {board}, build {m['build']}, model {tag}\n     note: {note}")

if __name__ == "__main__":
    main()
