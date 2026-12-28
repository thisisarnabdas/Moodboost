#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Enforce Moodboost module boundaries and removal of the legacy Widgets UI.

Layer model (docs/ADDING_A_FEATURE.md): a module may depend only on modules
in its own or a lower layer, never upward.

    0 foundation   mb_foundation
    1 vault        mb_vault
    2 data         mb_data
    3 services / feature logic
                   mb_wellness, mb_content, mb_games_logic, mb_tor,
                   mb_ai_helpers, mb_app_support, chatguard_moderation,
                   companion_core
    4 QML bridges  moodboost_qml_module (src/ui_qml), chatguard_qml,
                   companion_qml_module
    5 QML pages    qml/

Executables and test suites sit above all layers and may link anything
below them. Adding a feature module means registering it in MODULES below
(and in docs/ADDING_A_FEATURE.md); unregistered src/ modules are an error
so the layer decision is always explicit.
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
SKIP_PARTS = {"build", ".git", "docs", "translations", "third_party"}
SOURCE_EXTS = {".h", ".hpp", ".cpp", ".c", ".qml", ".py", ".cmake", ".txt"}
ALLOWLIST_FILE = ROOT / "tools" / "god_object_allowlist.txt"

# (path prefix, target/module name, layer). Longer prefixes first so that
# e.g. moderation/qml wins over moderation. Keep in sync with
# docs/ADDING_A_FEATURE.md.
MODULES = [
    ("moderation/qml", "chatguard_qml", 4),
    ("ai_companion/qml", "companion_qml_module", 4),
    ("src/foundation", "mb_foundation", 0),
    ("src/vault", "mb_vault", 1),
    ("src/data", "mb_data", 2),
    ("src/wellness", "mb_wellness", 3),
    ("src/content", "mb_content", 3),
    ("src/games_logic", "mb_games_logic", 3),
    ("src/tor", "mb_tor", 3),
    ("src/ai_helpers", "mb_ai_helpers", 3),
    ("src/app_support", "mb_app_support", 3),
    ("moderation", "chatguard_moderation", 3),
    ("ai_companion", "companion_core", 3),
    ("src/ui_qml", "moodboost_qml_module", 4),
    ("qml", "qml", 5),
]
TARGET_LAYER = {name: layer for _prefix, name, layer in MODULES}
TARGET_LAYER.update({
    "mb_resources_core": 0,
    "mb_resources_qml_fonts": 4,
    "mb_resources_qml_icons": 4,
    "mb_resources_qml_sounds": 4,
    "chatguard_resources": 3,
})
TOP_LAYER = 99  # executables / tests: may link any layer below

# QML canvas painting cannot read Theme tokens for every stroke; these two
# chart files are the only places allowed literal hex colors. New QML must
# use Theme tokens (docs/ADDING_A_FEATURE.md).
QML_HEX_ALLOWLIST = {
    "qml/wellness/MoodPieChart.qml",
    "qml/wellness/MoodTrendChart.qml",
}


def module_of(rel: str):
    """(module name, layer) for a repo-relative path, or (None, None)."""
    for prefix, name, layer in MODULES:
        if rel == prefix or rel.startswith(prefix + "/"):
            return name, layer
    return None, None


def walk_files():
    for p in ROOT.rglob("*"):
        if not p.is_file() or p.suffix.lower() not in SOURCE_EXTS:
            continue
        if any(part in SKIP_PARTS for part in p.parts):
            continue
        if p.suffix.lower() == ".py" and p.parent == ROOT / "tools":
            continue
        yield p


def read(p: Path) -> str:
    try:
        return p.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def main() -> int:
    errors: list[str] = []
    for p in walk_files():
        text = read(p)
        rel = p.relative_to(ROOT).as_posix()
        if rel in {"cmake/MoodboostDependencies.cmake", "CMakeLists.txt"}:
            pass

        # 1. Legacy Widgets UI must not return anywhere in first-party code.
        forbidden_legacy = [
            r"\bQWidget\b", r"Qt6::Widgets", r"Qt6::MultimediaWidgets",
            r"#include\s+[<\"](?:QMainWindow|QApplication|QSystemTrayIcon|QMenu)[>\"]",
            r"\bThemeService\b", r"\bMoodListModel\b",
            r"qml_port_contract.*MainWindow",
        ]
        if p.suffix.lower() in {".h", ".hpp", ".cpp", ".c", ".qml"}:
            for pat in forbidden_legacy:
                if re.search(pat, text):
                    errors.append(f"{rel}: forbidden legacy Widgets token /{pat}/")

        # 2. Native dependency ownership.
        if p.suffix.lower() in {".h", ".hpp", ".cpp", ".c"}:
            if re.search(r"#include\s*[<\"](?:MNN/|llm/)", text) or "MNN::" in text:
                if rel != "ai_companion/core/CompanionEngine.cpp":
                    errors.append(f"{rel}: MNN access belongs only in ai_companion/core/CompanionEngine.cpp")
            if re.search(r"#include\s*[<\"](?:cjose/|jansson\.h)", text):
                if not rel.startswith("src/vault/core/"):
                    errors.append(f"{rel}: cjose/Jansson include belongs only in src/vault/core")
            if "#include <QSoundEffect>" in text and rel != "src/ui_qml/games/GameAudio.cpp":
                errors.append(f"{rel}: QSoundEffect implementation belongs in GameAudio.cpp")

        # 3. CMake link ownership (MNN only companion_core; cjose/Jansson only vault).
        if p.name == "CMakeLists.txt":
            for line_no, line in enumerate(text.splitlines(), 1):
                stripped = line.split("#", 1)[0]
                if re.search(r"\bMNN\b|MOODBOOST_MNN", stripped):
                    if not rel.startswith("ai_companion/"):
                        errors.append(f"{rel}:{line_no}: MNN link/reference outside companion module")
                for token in ("cjose::cjose", "Jansson::Jansson"):
                    if token in stripped and rel not in {"cmake/MoodboostDependencies.cmake"}:
                        if not rel.startswith("src/vault/"):
                            errors.append(f"{rel}:{line_no}: {token} outside vault module")

    # 4. No new god objects (>800 lines) beyond the tracked allowlist.
    allowlist = set()
    if ALLOWLIST_FILE.exists():
        allowlist = {line.strip() for line in read(ALLOWLIST_FILE).splitlines() if line.strip()}
    for p in ROOT.rglob("*"):
        if not p.is_file() or p.suffix.lower() not in {".cpp", ".qml"}:
            continue
        if any(part in SKIP_PARTS for part in p.parts):
            continue
        rel = p.relative_to(ROOT).as_posix()
        lines = len(read(p).splitlines())
        if lines > 800 and rel not in allowlist:
            errors.append(f"{rel}: {lines} lines (>800) is not in tools/god_object_allowlist.txt")

    # 5. Layer direction for #include "..." (no upward dependencies).
    # Header ownership is derived from the tree: a header's include path is
    # its path relative to its module root (the PUBLIC include directory),
    # plus its bare file name (ai_companion/core is on the include path
    # itself). An include is an error only when every module that could own
    # it sits in a higher layer than the including file, so ambiguous paths
    # such as "core/Types.h" (foundation and moderation) never false-fire.
    header_owners: dict[str, set] = {}
    for prefix, name, layer in MODULES:
        base = ROOT / prefix
        if not base.is_dir():
            continue
        for header in base.rglob("*.h"):
            if any(part in SKIP_PARTS or part == "tests" for part in header.parts):
                continue
            include_path = header.relative_to(base).as_posix()
            header_owners.setdefault(include_path, set()).add((name, layer))
            header_owners.setdefault(header.name, set()).add((name, layer))

    for p in ROOT.rglob("*"):
        if not p.is_file() or p.suffix.lower() not in {".h", ".hpp", ".cpp"}:
            continue
        if any(part in SKIP_PARTS or part == "tests" for part in p.parts):
            continue
        rel = p.relative_to(ROOT).as_posix()
        module, layer = module_of(rel)
        if module is None:
            if rel.startswith("src/"):
                errors.append(
                    f"{rel}: not in a registered module; add it to MODULES in "
                    "tools/check_architecture.py (see docs/ADDING_A_FEATURE.md)")
            continue
        for include in re.findall(r'#include\s*"([^"]+)"', read(p)):
            owners = header_owners.get(include, set())
            if not owners or any(owner == module for owner, _l in owners):
                continue
            if all(owner_layer > layer for _owner, owner_layer in owners):
                names = ", ".join(sorted(owner for owner, _l in owners))
                errors.append(
                    f"{rel}: #include \"{include}\" belongs to {names} "
                    f"(higher layer than {module}, layer {layer}); "
                    "dependencies must point down, see docs/ADDING_A_FEATURE.md")

    # 6. Layer direction for CMake links, including modules declared with
    # mb_add_feature_module() (cmake/MoodboostFeature.cmake). Unknown
    # targets (Qt6::*, cjose/jansson, ...) are ignored; a new first-party
    # library target must be registered in TARGET_LAYER above.
    for cmakelists in ROOT.rglob("CMakeLists.txt"):
        if any(part in SKIP_PARTS for part in cmakelists.parts):
            continue
        rel = cmakelists.relative_to(ROOT).as_posix()
        if rel.startswith("third_party/"):
            continue
        text = "\n".join(
            line.split("#", 1)[0] for line in read(cmakelists).splitlines())

        defined: dict[str, int] = {}
        for kind, target in re.findall(
                r"\b(add_library|qt_add_library|add_executable|qt_add_executable)"
                r"\s*\(\s*([A-Za-z0-9_]+)", text):
            if "executable" in kind:
                defined[target] = TOP_LAYER
            elif target in TARGET_LAYER:
                defined[target] = TARGET_LAYER[target]
            elif target.startswith(("mb_", "chatguard", "companion")):
                errors.append(
                    f"{rel}: library target {target} is not registered in "
                    "TARGET_LAYER in tools/check_architecture.py "
                    "(see docs/ADDING_A_FEATURE.md)")

        link_calls = re.findall(
            r"\btarget_link_libraries\s*\(\s*([A-Za-z0-9_]+)([^)]*)\)",
            text, re.S)
        link_calls += re.findall(
            r"\bmb_add_feature_module\s*\(\s*([A-Za-z0-9_]+)([^)]*)\)",
            text, re.S)
        for target, body in link_calls:
            source_layer = defined.get(target, TARGET_LAYER.get(target))
            if source_layer is None:
                continue
            for token in re.findall(r"[A-Za-z0-9_]+", body):
                token_layer = TARGET_LAYER.get(token)
                if token_layer is not None and token_layer > source_layer:
                    errors.append(
                        f"{rel}: {target} (layer {source_layer}) links "
                        f"{token} (layer {token_layer}); dependencies must "
                        "point down, see docs/ADDING_A_FEATURE.md")

    # 7. No debug/info logging in shipped code. User content must never
    # reach a log; qWarning/qCritical stay available for genuine errors
    # but must not interpolate user content either. Tests may log.
    for p in ROOT.rglob("*"):
        if not p.is_file() or p.suffix.lower() not in {".h", ".hpp", ".cpp", ".qml"}:
            continue
        if any(part in SKIP_PARTS or part == "tests" for part in p.parts):
            continue
        rel = p.relative_to(ROOT).as_posix()
        if module_of(rel)[0] is None and not rel.startswith("src/"):
            continue
        text = read(p)
        for pat in (r"\bqDebug\s*\(", r"\bqInfo\s*\(", r"\bconsole\.log\s*\("):
            if re.search(pat, text):
                errors.append(
                    f"{rel}: forbidden logging token /{pat}/ in shipped code "
                    "(never log user content; see docs/ADDING_A_FEATURE.md)")

    # 8. QML colors come from Theme tokens, not literal hex values.
    for p in ROOT.rglob("*.qml"):
        if any(part in SKIP_PARTS for part in p.parts):
            continue
        rel = p.relative_to(ROOT).as_posix()
        if rel in QML_HEX_ALLOWLIST:
            continue
        if re.search(r'"#[0-9a-fA-F]{3,8}"', read(p)):
            errors.append(
                f"{rel}: literal hex color; use Theme tokens "
                "(see docs/ADDING_A_FEATURE.md)")

    if errors:
        print("Architecture checks FAILED:")
        for err in errors:
            print("  -", err)
        return 1
    print("Architecture checks passed (boundaries, legacy removal, god-object "
          "allowlist, layer direction, logging, Theme tokens).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
