Import("env")
import json
import os
import re
import shutil

GITHUB_RAW_BASE = "https://raw.githubusercontent.com/debartoloa/ChronoRing/main/firmware"

TARGET_DEFINITIONS = [
    ("freenove_esp32_s3_n16r8", "freenove_esp32s3_display", "chronoring_freenove_esp32s3_display.bin"),
    ("esp32_classic", "esp32_classic_headless", "chronoring_esp32_classic_headless.bin"),
    ("esp32_c3", "esp32_c3_headless", "chronoring_esp32c3_headless.bin"),
]

ENV_TO_TARGET = {
    pio_env: (target_id, filename)
    for pio_env, target_id, filename in TARGET_DEFINITIONS
}


def read_fw_version(project_dir):
    pins_path = os.path.join(project_dir, "src", "hardware_pins.h")
    if os.path.isfile(pins_path):
        with open(pins_path, "r", encoding="utf-8") as f:
            content = f.read()
        m = re.search(r'#define\s+CHRONORING_FW_VERSION\s+"([^"]+)"', content)
        if m:
            return m.group(1).strip()
    return "0.0.0"


def read_release_notes(project_dir, version):
    changelog_path = os.path.join(project_dir, "CHANGELOG.md")
    if os.path.isfile(changelog_path):
        with open(changelog_path, "r", encoding="utf-8") as f:
            lines = f.readlines()
        in_section = False
        bullets = []
        header_prefix = f"## [{version}]"
        for line in lines:
            stripped = line.strip()
            if stripped.startswith("## ["):
                if in_section:
                    break
                if stripped.startswith(header_prefix):
                    in_section = True
                continue
            if in_section and stripped.startswith("- **"):
                clean = re.sub(r"\*\*([^*]+)\*\*", r"\1", stripped[2:])
                clean = re.sub(r"`([^`]+)`", r"\1", clean)
                bullets.append(clean)
                if len(bullets) >= 2:
                    break
        if bullets:
            summary = " | ".join(bullets)
            return summary[:220] + ("..." if len(summary) > 220 else "")
    return "Miglioramenti stabilita e auto-update OTA"


def update_manifest(project_dir, out_dir):
    version = read_fw_version(project_dir)
    release_notes = read_release_notes(project_dir, version)
    manifest_path = os.path.join(out_dir, "manifest.json")

    targets = {}
    for _, target_id, filename in TARGET_DEFINITIONS:
        bin_path = os.path.join(out_dir, filename)
        size_bytes = os.path.getsize(bin_path) if os.path.isfile(bin_path) else 0
        targets[target_id] = {
            "file": filename,
            "url": f"{GITHUB_RAW_BASE}/{filename}",
            "size": size_bytes,
        }

    manifest = {
        "version": version,
        "release_notes": release_notes,
        "targets": targets,
    }

    with open(manifest_path, "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2, ensure_ascii=False)
        f.write("\n")

    print(f"[EXPORT] manifest.json aggiornato (v{version})")


def export_firmware_bin(source, target, env):
    pio_env = env.subst("$PIOENV")
    target_info = ENV_TO_TARGET.get(pio_env)
    if not target_info:
        return
    _, out_name = target_info
    src_bin = str(target[0])
    project_dir = env.subst("$PROJECT_DIR")
    out_dir = os.path.join(project_dir, "firmware")
    os.makedirs(out_dir, exist_ok=True)
    dst_bin = os.path.join(out_dir, out_name)
    shutil.copy2(src_bin, dst_bin)
    size_kb = os.path.getsize(dst_bin) / 1024.0
    print(f"[EXPORT] {pio_env} -> firmware/{out_name} ({size_kb:.1f} KB)")
    update_manifest(project_dir, out_dir)


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", export_firmware_bin)
