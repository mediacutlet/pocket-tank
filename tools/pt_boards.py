"""pt_boards.py - the boards a release ships for, and which one an image is.

0.3.0 ships one image per board (docs/BOARDS.md). The image says which board
it is for: a marker right after its app descriptor (firmware/main/
net_port_esp.c, common/version.h PT_BOARD_MARKER_OFFSET), so the release tools
read the board from the image itself - a mixed-up build dir can never publish
the 1.8's image under the bowl's name.
"""
import os, sys

# id (version.h PT_BOARD), the maker's name, the sdkconfig fragment on top of
# sdkconfig.defaults (None = the 1.8, the default build)
BOARDS = [
    ("amoled18",  "Waveshare ESP32-S3-Touch-AMOLED-1.8",  None),
    ("round175c", "Waveshare ESP32-S3-Touch-AMOLED-1.75C", "sdkconfig.round"),
    ("watch206",  "Waveshare ESP32-S3-Touch-AMOLED-2.06",  "sdkconfig.watch"),
    ("square216", "Waveshare ESP32-S3-Touch-AMOLED-2.16",  "sdkconfig.square"),
]
IDS = [b[0] for b in BOARDS]
MAGIC = b"PTBOARD\0"
MARKER_OFFSET = 0x120          # the image header (24) + the first segment's header (8) + esp_app_desc_t (256)


# THE BENCH-ONLY COMMANDS (0.4.4): a build made for a bench (PT_POWER_BENCH=1: the console's p4sleep / tab5off) is never
# a release. Every packer of a release image calls this on the app: it stops the run if one of those commands is in it.
BENCH_ONLY = (b"p4sleep", b"tab5off")
def refuse_bench_image(path):
    data = open(path, "rb").read()
    found = [w.decode() for w in BENCH_ONLY if w in data]
    if found:
        sys.exit(f"{path}: a bench build (it has {', '.join(found)}: PT_POWER_BENCH=1) - not a release image; "
                 "rebuild without PT_POWER_BENCH")
    return path

def board_of_image(path):
    """the board id an app image is for; exits when it carries no marker"""
    with open(path, "rb") as f:
        f.seek(MARKER_OFFSET)
        mk = f.read(32)
    if mk[:8] != MAGIC:
        sys.exit(f"{path}: no board marker at 0x{MARKER_OFFSET:x} - built before 0.3.0's per-board images?")
    board = mk[8:].split(b"\0")[0].decode()
    if board not in IDS:
        sys.exit(f"{path}: board marker '{board}' is none of {IDS}")
    return board


def build_of_image(path):
    """the build id an app image carries (esp_app_desc_t.version, 32 bytes at 0x30: the
    firmware's PROJECT_VER, what the tank itself reports as its build)"""
    with open(path, "rb") as f:
        f.seek(0x20)
        desc = f.read(48)
    if desc[:4] != b"\x32\x54\xcd\xab":
        sys.exit(f"{path}: no app descriptor at 0x20")
    return desc[16:48].split(b"\0")[0].decode()


# THE IMAGE'S OWN RELEASE (0.4.5 review): the build id says which commit, not which release - a G8 set built at "0.4.4
# alpha" passed under manifests claiming 0.4.5. The release and stage (common/version.h PT_RELEASE, PT_RELEASE_STAGE) are
# in every image as string literals of their own: "0.4.5" and "alpha" each NUL-delimited in .rodata (main.c's boot line
# passes them as %s arguments, on every board), and on the pocket boards also the one literal "v0.4.5 alpha (build "
# (director.c's Improv answer; the P4 builds leave it out). Read 2026-12-16 from the G8 builds and the b2/afp builds of
# all six worlds: exactly one such release string and one stage word in each.
import re as _re
STAGES = ("alpha", "beta", "dev")
_REL_LIT = _re.compile(rb"(?<=\0)(\d+\.\d+\.\d+(?:\.\d+)?)\0")
_IMPROV_LIT = _re.compile(rb"v(\d+\.\d+\.\d+(?:\.\d+)?) ([a-z]+) \(build ")
def release_of_image(data):
    """(release, stage, None) read from an app image's own strings (above), or (None, None, why) when it does not say
    one release and one stage"""
    rels = sorted({m.group(1).decode() for m in _REL_LIT.finditer(data)})
    if len(rels) != 1:
        return None, None, (f"the image names {'no release' if not rels else 'more than one release (' + ', '.join(rels) + ')'} "
                            f"of its own (common/version.h PT_RELEASE as a string)")
    improv = {(m.group(1).decode(), m.group(2).decode()) for m in _IMPROV_LIT.finditer(data)}
    stages = sorted({s for s in STAGES if b"\0" + s.encode() + b"\0" in data} | {st for _, st in improv})
    if len(improv) > 1 or any(r != rels[0] for r, _ in improv):
        return None, None, f"the image's own release strings disagree ({rels[0]}; {', '.join(f'v{r} {st}' for r, st in sorted(improv))})"
    if improv:
        stages = [next(iter(improv))[1]]
    if len(stages) != 1:
        return None, None, (f"the image names {'no stage' if not stages else 'more than one stage (' + ', '.join(stages) + ')'} "
                            f"of its own (common/version.h PT_RELEASE_STAGE: {'/'.join(STAGES)})")
    return rels[0], stages[0], None


# THE BIG SCREENS (0.4.5, docs/home-wifi-0.4.4.md section 12): their updates over Wi-Fi need a manifest per board too,
# from the RADIO build (tools/flash_p4.sh --radio, flash_tab5.sh --radio; PT_P4_RADIO=1 + sdkconfig.p4radio). A radio
# image says so after its board's name and the name's 0 in its marker ("hosted": common/home_net.h HN_RADIO_TAG) - the
# tank refuses an image without it over Wi-Fi, and so does big_board_of_image. Kept apart from BOARDS: the pocket
# installer and the crew release list only the pocket boards.
BIG_BOARDS = [
    ("p4home101", "Waveshare ESP32-P4-WIFI6-Touch-LCD-10.1"),
    ("tab5",      "M5Stack Tab5"),
    ("p4lcd8",    "Waveshare ESP32-P4 8 inch"),
    ("p4lcd7",    "Waveshare ESP32-P4 7 inch"),
]
BIG_IDS = [b[0] for b in BIG_BOARDS]
RADIO_TAG = b"hosted"
def marker_of_image(path):
    """(board, the bytes after the board's 0) from an app image's marker; None when it has none"""
    with open(path, "rb") as f:
        f.seek(MARKER_OFFSET)
        mk = f.read(32)
    if mk[:8] != MAGIC:
        return None
    field = mk[8:32]
    board, _, rest = field.partition(b"\0")
    return board.decode(errors="replace"), rest
def big_board_of_image(path):
    """the big screen a RADIO image is for; exits for any other image, a big screen's built without the radio among them"""
    m = marker_of_image(path)
    if not m:
        sys.exit(f"{path}: no board marker at 0x{MARKER_OFFSET:x}")
    board, rest = m
    if board not in BIG_IDS:
        sys.exit(f"{path}: board marker '{board}' is none of the big screens {BIG_IDS}")
    if rest.split(b"\0")[0] != RADIO_TAG:
        sys.exit(f"{path}: the {board} image was built WITHOUT the radio (no '{RADIO_TAG.decode()}' in its marker) - "
                 f"over Wi-Fi it would leave a tank with no Wi-Fi and no link; build it with --radio")
    return board


def name_of(board):
    return next(b[1] for b in BOARDS if b[0] == board)


# 0.4.4 (the I2C fix; the integration review of rel-0.4.4): a release image must carry the PATCHED I2C driver and must
# not carry the bench's fault command. The patched driver's marker string (firmware/i2c-s3/esp_driver_i2c/i2c_master.c
# pt_i2c_patched_marker, logged at boot by i2c_guard.c) is required; the fault command's log lines ("i2cfault:") refuse.
I2C_PATCHED_MARK = b"PT-I2C-PATCHED-5.4.1"
I2C_FAULT_MARK = b"i2cfault:"
def check_release_image(path):
    """exits unless the app image is fit to ship: the patched I2C driver in, the bench's fault command out"""
    with open(path, "rb") as f:
        data = f.read()
    if I2C_FAULT_MARK in data:
        sys.exit(f"{path}: a BENCH build (the i2cfault command is in it: -DPT_I2C_FAULT=1) - never a release image")
    if I2C_PATCHED_MARK not in data:
        sys.exit(f"{path}: no patched I2C driver in it (built with -DPT_I2C_STOCK=1, or not on ESP-IDF 5.4.1) - never a release image")


# THE PROJECT'S SIGNING KEY (0.4.5 audit): an image signed by any other key installs by cable and then can never take an
# update (the tank checks an update against the key in the RUNNING image's own signature block: tools/ota_key.sh), and a
# release signed by another key is refused by every tank in the field. So the release tools hold each image to this one
# PUBLIC key digest: SHA-256 of the key as the secure-boot-v2 signature block carries it (block bytes 36..812: n, e,
# rinv, m'), the digest `espsecure.py signature_info_v2` prints and `tools/ota_key.sh --pub` gives from the key file.
# Read 2026-12-16 from signed images only (never the private key): the 0.3.0 OTA image (ota/pocket_tank-v0.3.0.bin),
# the 0.4.3 crew OTA test images (four boards) and the eight 0.4.5 gate G8 builds - all the same key.
PROJECT_KEY_DIGEST = "b66ba1844cd7ac95b53b5591aec0d1952ee7af3910b9ed669c246e4fad078bb9"
SIG_SECTOR, SIG_BLOCK_LEN = 4096, 1216


def _mgf1(seed, n):
    import hashlib
    out, c = b"", 0
    while len(out) < n:
        out += hashlib.sha256(seed + c.to_bytes(4, "big")).digest(); c += 1
    return out[:n]


def signature_of_image(data):
    """(key digest hex, None) when the image's first signature block is a valid RSA-3072 secure-boot-v2 block whose
    signature (RSA-PSS, SHA-256, MGF1-SHA-256, 32-byte salt) verifies over the image before the signature sector with the
    key the block itself carries - what the tank's esp_ota_end checks; else (None, why). Pure Python: no cryptography
    package (CI and the bench run plain python3)."""
    import hashlib, struct, zlib
    if len(data) < 2 * SIG_SECTOR or len(data) % SIG_SECTOR:
        return None, f"size {len(data)} is not a whole number of 4 KB sectors with a signature sector at the end"
    blk = data[-SIG_SECTOR:-SIG_SECTOR + SIG_BLOCK_LEN]
    if blk[0] != 0xE7 or blk[1] != 0x02:
        return None, "no RSA signature block (magic 0xE7, version 2) in the last 4 KB sector: unsigned"
    if zlib.crc32(blk[:1196]) & 0xFFFFFFFF != struct.unpack("<I", blk[1196:1200])[0]:
        return None, "the signature block's CRC does not match"
    digest = hashlib.sha256(data[:-SIG_SECTOR]).digest()
    if blk[4:36] != digest:
        return None, "the signature block's image digest is not this image's (changed after signing)"
    n = int.from_bytes(blk[36:420], "little"); e = struct.unpack("<I", blk[420:424])[0]
    s = int.from_bytes(blk[812:1196], "little")
    if n.bit_length() != 3072 or e < 3 or not 0 < s < n:
        return None, "the signature block's key or signature is malformed"
    em = pow(s, e, n).to_bytes(384, "big")       # EMSA-PSS-VERIFY, emBits 3071
    h, masked = em[-33:-1], em[:-33]
    if em[-1] != 0xBC or masked[0] & 0x80:
        return None, "the signature does not verify (RSA-PSS encoding)"
    db = bytes(x ^ y for x, y in zip(masked, _mgf1(h, len(masked))))
    db = bytes([db[0] & 0x7F]) + db[1:]
    ps, salt = db[:-33], db[-32:]
    if any(ps) or db[-33] != 1 or hashlib.sha256(b"\0" * 8 + digest + salt).digest() != h:
        return None, "the signature does not verify (RSA-PSS)"
    return hashlib.sha256(blk[36:812]).hexdigest(), None


def signing_problem(data, pinned=None):
    """None when the image is signed, verifies, and its key is the project's (pinned: a digest to hold it to instead -
    the selftests' throwaway key); else why not"""
    key, why = signature_of_image(data)
    if why:
        return why
    want = pinned or PROJECT_KEY_DIGEST
    if key != want:
        return (f"signed with another key (public key digest {key[:16]}..., the project's is {want[:16]}...): "
                "no tank in the field would take it - sign with firmware/keys/ota_signing_key.pem (tools/ota_key.sh)")
    return None


def check_project_signature(path, pinned=None):
    """exits unless the image at path is signed with the project's key (signing_problem)"""
    why = signing_problem(open(path, "rb").read(), pinned)
    if why:
        sys.exit(f"{path}: {why}")
    return path
