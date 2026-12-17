#!/usr/bin/env python3
"""check_release_assets.py - the gate before a release is published (0.4.5 audit, item 2): every board's manifest and
image on the GitHub release, read back and checked. Read-only: it downloads, never uploads, edits or publishes.

    tools/check_release_assets.py v0.4.5 --c6 C6.bin            # the DRAFT (or published) release, through `gh release download`
    tools/check_release_assets.py v0.4.5-rc1 --pocket-only         # a pre-release with the four pocket boards only (no --c6)
    tools/check_release_assets.py v0.4.5 --c6 C6.bin --http     # a PUBLISHED release, over its public download URLs
    tools/check_release_assets.py v0.4.5 --c6 C6.bin --dir DIR  # a local folder of the same files (offline; the selftest's way)

C6.bin: the relay staged with the release (tools/build_c6.sh's pocket_tank_c6.bin), REQUIRED unless --pocket-only.

A draft's assets are reachable only through gh (the public URLs answer 404 until it is published), so gh is the main way.
For each board - the four pocket boards and, unless --pocket-only, the four big screens - latest-<board>.json and the
image it names are checked:
  - the manifest: its board; its release = the tag's (v0.4.5 and v0.4.5-rc1 both mean 0.4.5; --release to say otherwise)
    and release_num its encoding; app.url = <the tag's download URL>/pocket_tank-v<release>-<board>.bin; min_from not
    above the release;
  - the image: its size and SHA-256 = the manifest's; its own board marker = the board (a pocket board: no bench build, the
    patched I2C driver; a big screen: built WITH the radio); its own build id = the manifest's build; its own release and stage (the strings common/version.h puts in it:
    pt_boards.py release_of_image) = the tag's release and the manifest's release and stage, never "dev"; its signature
    verifies and was made with the PROJECT's key (pt_boards.py PROJECT_KEY_DIGEST);
  - a big screen's relay: recorded (version, SHA-256, since), the version pinned in firmware-c6/relay-builds.txt, since not
    above the release and min_from not below since, the same relay on every big screen; --c6 <pocket_tank_c6.bin>: the
    recorded SHA-256 and version are that image's, and it is its version's pinned build. --c6 is required for the big
    screens (0.4.5 review B): firmware-c6/relay-builds.txt pins each version's app_elf_sha256, not the image file's
    SHA-256 the manifest records, so without the image a recorded hash (all zeros, say) could not be held to anything.
    An all-zero recorded SHA-256 is refused in any case.
  - across boards (0.4.5 review C): needs_cable false in every manifest; the four pocket images share one build id and the
    four big screens share one. The two groups may differ: CI builds the pocket boards from the PUBLIC tag's commit
    (release.yml), the big screens are built by hand from dev's FINAL head (docs/release-0.4.5.md steps 3, 7, 10a), and
    the two commits hold the same tree under different hashes. Both ids are printed;
  - --crew-dir <the packed crew page folder> (make_crew_big.py --out): each big screen's install manifest there
    (manifest-<board>[-<v>].json and its -erase twin) names an app (fw-<v>/<board>/pocket_tank.bin) byte for byte the
    release's own image for that board.
Exit 0 only if every board passes. tools/test_check_release_assets.py is its selftest."""
import argparse, hashlib, json, os, re, shutil, subprocess, sys, tempfile, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import pt_boards                                            # noqa: E402
import c6_stage_header                                      # noqa: E402

REPO = "mediacutlet/pocket-tank"


def release_num(s):
    a, b, c, d = (list(map(int, s.split("."))) + [0, 0, 0, 0])[:4]
    return (a << 24) | (b << 16) | (c << 8) | d


def release_of_tag(tag):
    m = re.fullmatch(r"v(\d+\.\d+\.\d+(?:\.\d+)?)(?:-[0-9A-Za-z.]+)?", tag)
    return m.group(1) if m else None


def quiet(fn, *a):
    """(the value, None) or (None, why) from a pt_boards check that stops the run on a fault"""
    try:
        return fn(*a), None
    except SystemExit as e:
        return None, str(e)


def check_board(board, d, release, base, big):
    """the problems with one board's manifest and image in folder d (an empty list: it passes)"""
    bad = []
    mp = os.path.join(d, f"latest-{board}.json")
    if not os.path.isfile(mp):
        return [f"no latest-{board}.json on the release"], None
    try:
        m = json.load(open(mp))
    except ValueError as e:
        return [f"latest-{board}.json is not JSON ({e})"], None
    if not isinstance(m, dict) or not isinstance(m.get("app"), dict):
        return [f"latest-{board}.json has no app"], None
    if m.get("board") != board:
        bad.append(f"the manifest says board {m.get('board')!r}")
    if m.get("release") != release:
        bad.append(f"the manifest says release {m.get('release')!r}, the tag {release}")
    elif m.get("release_num") != release_num(release):
        bad.append(f"release_num {m.get('release_num')} is not {release}'s ({release_num(release)})")
    try:
        if release_num(str(m.get("min_from"))) > release_num(release):
            bad.append(f"min_from {m.get('min_from')} is above the release")
    except ValueError:
        bad.append(f"min_from {m.get('min_from')!r} is not a release")
    name = f"pocket_tank-v{release}-{board}.bin"
    url = m["app"].get("url")
    if url != f"{base}/{name}":
        bad.append(f"app.url is {url!r}, not {base}/{name}")
    ip = os.path.join(d, name)
    if not os.path.isfile(ip):
        return bad + [f"no {name} on the release"], m
    data = open(ip, "rb").read()
    if m["app"].get("size") != len(data):
        bad.append(f"the image is {len(data)} B, the manifest says {m['app'].get('size')}")
    if m["app"].get("sha256") != hashlib.sha256(data).hexdigest():
        bad.append("the image's SHA-256 is not the manifest's")
    for fn in ((pt_boards.big_board_of_image,) if big else (pt_boards.board_of_image, pt_boards.check_release_image)) + \
              (pt_boards.refuse_bench_image,):
        got, why = quiet(fn, ip)
        if why:
            bad.append(why.replace(ip + ": ", ""))
        elif fn in (pt_boards.big_board_of_image, pt_boards.board_of_image) and got != board:
            bad.append(f"the image's own marker says {got!r}")
    got, why = quiet(pt_boards.build_of_image, ip)
    if why or got != m.get("build"):
        bad.append(f"the image's build id is {got!r}, the manifest's {m.get('build')!r}" if not why else why)
    irel, istage, why = pt_boards.release_of_image(data)  # (0.4.5 review) the image's OWN release and stage, not the manifest's word
    if why:
        bad.append(why)
    else:
        if irel != release or irel != m.get("release"):
            bad.append(f"the image itself is release {irel} {istage}, the manifest says {m.get('release')!r} and the tag {release}")
        if istage != m.get("stage"):
            bad.append(f"the image's stage is {istage!r}, the manifest's {m.get('stage')!r}")
        if istage == "dev":
            bad.append("the image is a 'dev' build (common/version.h PT_RELEASE_STAGE): never a release")
    why = pt_boards.signing_problem(data)
    if why:
        bad.append(why)
    if big:
        bad += relay_problems(m, release)
    return bad, m


def relay_problems(m, release):
    r = m.get("relay")
    if not isinstance(r, dict):
        return ["no relay recorded (make_ota_manifest.py --c6)"]
    bad = []
    if not isinstance(r.get("version"), int) or r["version"] < 1:
        bad.append(f"the relay's version {r.get('version')!r} is not a relay version")
    elif f"relay-v{r['version']}" not in c6_stage_header.pins():
        bad.append(f"relay-v{r['version']} is not pinned in firmware-c6/relay-builds.txt")
    if not re.fullmatch(r"[0-9a-f]{64}", str(r.get("sha256"))):
        bad.append("the relay's SHA-256 is not recorded")
    elif r["sha256"] == "0" * 64:
        bad.append("the relay's SHA-256 is all zeros: no relay image's")
    since = str(r.get("since"))
    try:
        if release_num(since) > release_num(release):
            bad.append(f"the relay's since {since} is above the release")
        elif release_num(str(m.get("min_from"))) < release_num(since):
            bad.append(f"min_from {m.get('min_from')} is below the relay's since {since} (a tank that skipped it would not be told the cable)")
    except ValueError:
        bad.append(f"the relay's since {r.get('since')!r} is not a release")
    return bad


def c6_problems(c6_path, relays):
    img = open(c6_path, "rb").read()
    v, sha = c6_stage_header.image_relay_version(img), hashlib.sha256(img).hexdigest()
    bad = []
    if v is None:
        return [f"{c6_path}: not our relay (no relay-v<N> in its app description)"]
    why = c6_stage_header.pin_check(img)
    if why:
        bad.append(f"{c6_path}: {why}")
    for board, r in relays.items():
        if r.get("version") != v or r.get("sha256") != sha:
            bad.append(f"{board}: the relay recorded (v{r.get('version')} {str(r.get('sha256'))[:12]}) is not --c6's (v{v} {sha[:12]})")
    return bad


def crew_problems(crew, d, release):
    """the crew page's apps (make_crew_big.py: manifest-<board>[-<v>].json and manifest-<board>-erase[-<v>].json, each
    naming fw-<v>/<board>/pocket_tank.bin, or firmware/... before version_names) against the release's own images"""
    bad = []
    for board in pt_boards.BIG_IDS:
        rel_img = os.path.join(d, f"pocket_tank-v{release}-{board}.bin")
        want = hashlib.sha256(open(rel_img, "rb").read()).hexdigest() if os.path.isfile(rel_img) else None
        found = 0
        for kind in ("", "-erase"):
            names = [f for f in os.listdir(crew) if re.fullmatch(rf"manifest-{board}{kind}(-[0-9a-f]{{8}})?\.json", f)]
            if len(names) != 1:
                bad.append(f"crew page: {len(names) or 'no'} manifest-{board}{kind}*.json" + (f" ({', '.join(names)})" if names else ""))
                continue
            try:
                parts = json.load(open(os.path.join(crew, names[0])))["builds"][0]["parts"]
                apps = [p["path"] for p in parts if os.path.basename(p["path"]) == "pocket_tank.bin"]
            except Exception as e:
                bad.append(f"crew page: {names[0]} unreadable ({e})"); continue
            if len(apps) != 1:
                bad.append(f"crew page: {names[0]} names {len(apps)} apps"); continue
            root, ap_ = os.path.realpath(crew), os.path.realpath(os.path.join(crew, apps[0]))
            if os.path.commonpath([root, ap_]) != root:
                bad.append(f"crew page: {names[0]} names an app outside the page ({apps[0]})"); continue
            if not os.path.isfile(ap_):
                bad.append(f"crew page: {names[0]} names {apps[0]}, not in the folder"); continue
            got = hashlib.sha256(open(ap_, "rb").read()).hexdigest()
            if want is None:
                bad.append(f"crew page: {board}'s app cannot be compared (no pocket_tank-v{release}-{board}.bin on the release)")
            elif got != want:
                bad.append(f"crew page: {names[0]}'s app {apps[0]} is not the release's {board} image "
                           f"(sha256 {got[:12]}, the release's {want[:12]})")
            else:
                found += 1
        if found == 2:
            print(f"  crew page: {board} is the release's image")
    return bad


def fetch_gh(tag, repo, boards, d):
    """the manifests, then the images they name, from the release (a draft included) through gh: read only"""
    def dl(pattern):
        r = subprocess.run(["gh", "release", "download", tag, "--repo", repo, "--dir", d, "--pattern", pattern, "--clobber"],
                           capture_output=True, text=True)
        return r.returncode == 0, (r.stderr or r.stdout).strip()
    ok, why = dl("latest-*.json")
    if not ok:
        sys.exit(f"check_release_assets: gh release download {tag} --repo {repo}: {why}")
    for b in boards:
        mp = os.path.join(d, f"latest-{b}.json")
        if os.path.isfile(mp):
            name = None
            try:
                name = os.path.basename(str(json.load(open(mp))["app"]["url"]))
            except Exception:
                pass
            if name and re.fullmatch(r"pocket_tank-v[0-9.]+-[a-z0-9]+\.bin", name):
                dl(name)                                 # (a missing one shows as "no <name> on the release")


def fetch_http(tag, repo, boards, d, base):
    """a PUBLISHED release, over its public URLs: the manifests, then only the images under this tag's own URL"""
    def get(url, path):
        try:
            with urllib.request.urlopen(url, timeout=60) as r, open(path, "wb") as f:
                shutil.copyfileobj(r, f)
        except Exception as e:
            print(f"  (could not fetch {url}: {e})")
    for b in boards:
        mp = os.path.join(d, f"latest-{b}.json")
        get(f"{base}/latest-{b}.json", mp)
        try:
            url = str(json.load(open(mp))["app"]["url"])
        except Exception:
            continue
        name = os.path.basename(url)
        if url == f"{base}/{name}" and re.fullmatch(r"pocket_tank-v[0-9.]+-[a-z0-9]+\.bin", name):
            get(url, os.path.join(d, name))


def main(argv=None):
    ap = argparse.ArgumentParser(description="check a release's manifests and images before it is published (read-only)")
    ap.add_argument("tag", help="the release's tag, e.g. v0.4.5 or v0.4.5-rc1")
    how = ap.add_mutually_exclusive_group()
    how.add_argument("--dir", help="check a local folder of the same files instead (offline)")
    how.add_argument("--http", action="store_true", help="fetch over the public download URLs (a published release only)")
    ap.add_argument("--pocket-only", action="store_true", help="the four pocket boards only (a pre-release without the big screens)")
    ap.add_argument("--release", help="the release the manifests must say (default: from the tag)")
    ap.add_argument("--repo", default=REPO)
    ap.add_argument("--base-url", help="the images' URL (default: https://github.com/<repo>/releases/download/<tag>)")
    ap.add_argument("--crew-dir", help="the packed crew big-screen page (make_crew_big.py --out): its apps must be the release's images")
    ap.add_argument("--c6", help="the relay staged with the release (pocket_tank_c6.bin): the big screens' records held to "
                                 "it; required unless --pocket-only")
    a = ap.parse_args(argv)
    if not a.pocket_only and not a.c6:
        ap.error("the big screens need --c6 <pocket_tank_c6.bin> (the relay staged with the release): their recorded relay "
                 "SHA-256 is held to that image (relay-builds.txt pins the ELF's hash, not the image's); or --pocket-only")
    if a.c6 and not os.path.isfile(a.c6):
        ap.error(f"--c6 {a.c6}: no such file")
    if a.crew_dir and (a.pocket_only or not os.path.isdir(a.crew_dir)):
        ap.error(f"--crew-dir {a.crew_dir}: " + ("the crew page is the big screens': not with --pocket-only" if a.pocket_only
                                               else "no such folder"))
    release = a.release or release_of_tag(a.tag)
    if not release:
        sys.exit(f"check_release_assets: {a.tag!r} is not a release tag (v<x.y.z>[-suffix]); give --release")
    base = a.base_url or f"https://github.com/{a.repo}/releases/download/{a.tag}"
    boards = [(b, False) for b in pt_boards.IDS] + ([] if a.pocket_only else [(b, True) for b in pt_boards.BIG_IDS])
    tmp = None
    if a.dir:
        d = a.dir
    else:
        d = tmp = tempfile.mkdtemp(prefix="check-release-")
        (fetch_http(a.tag, a.repo, [b for b, _ in boards], d, base) if a.http
         else fetch_gh(a.tag, a.repo, [b for b, _ in boards], d))
    try:
        print(f"check_release_assets: {a.tag} (release {release}), {len(boards)} boards, "
              f"{'from ' + a.dir if a.dir else 'over HTTP' if a.http else 'through gh'}")
        fails, relays, mans = 0, {}, {}
        for board, big in boards:
            bad, m = check_board(board, d, release, base, big)
            if m:
                mans[board] = m
                if m.get("needs_cable") is not False:
                    bad.append(f"needs_cable is {m.get('needs_cable')!r}, not false: no tank would take it over Wi-Fi")
            if big and m and isinstance(m.get("relay"), dict):
                relays[board] = m["relay"]
            print(f"  {'ok  ' if not bad else 'FAIL'} {board}" + (f" (build {m.get('build')})" if m and not bad else ""))
            for why in bad:
                print(f"         {why}")
            fails += bool(bad)
        extra = []
        if len({(r.get("version"), r.get("sha256")) for r in relays.values()}) > 1:
            extra.append("the big screens record different relays: " +
                         ", ".join(f"{b} v{r.get('version')} {str(r.get('sha256'))[:12]}" for b, r in relays.items()))
        for group, ids in (("pocket", pt_boards.IDS), ("big-screen", [] if a.pocket_only else pt_boards.BIG_IDS)):
            builds = {b: mans[b].get("build") for b in ids if b in mans}
            if len(set(builds.values())) > 1:
                extra.append(f"the {group} images are not one build: " + ", ".join(f"{b} {v}" for b, v in builds.items()))
            elif builds:
                print(f"  {group} build: {next(iter(builds.values()))}")
        if a.crew_dir:
            extra += crew_problems(a.crew_dir, d, release)
        if a.c6:
            if a.pocket_only:
                extra.append("--c6 with --pocket-only: no big screen to hold to it")
            else:
                extra += c6_problems(a.c6, relays)
        for why in extra:
            print(f"  FAIL {why}")
        fails += len(extra)
        print(f"check_release_assets: {'PASS - all ' + str(len(boards)) + ' boards' if not fails else f'{fails} FAILED - do not publish'}")
        return 1 if fails else 0
    finally:
        if tmp:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
