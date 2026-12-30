import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LANGUAGES = ROOT / "resources/languages"
KEY_RE = re.compile(r'\b(?:qsTr|tr|text)\(\s*"([a-z0-9_]+(?:\.[a-z0-9_]+)+)"')
FIELD_RE = re.compile(r"\{([^{}]*)\}")
IGNORED_KEYS = {"dot.key"}


def flatten(node, prefix=""):
    out = {}
    for k, v in node.items():
        if isinstance(v, dict) and not set(v) <= {"ht", "at"}:
            out.update(flatten(v, prefix + k + "."))
        else:
            out[prefix + k] = v
    return out


def load(path):
    return flatten(json.loads(path.read_text(encoding="utf-8")))


def fields(text):
    plain = text.replace("{{", "").replace("}}", "")
    return sorted(re.split(r"[:!]", field, maxsplit=1)[0] for field in FIELD_RE.findall(plain))


def tour_entries():
    steps = json.loads((ROOT / "resources/tutorial.json").read_text(encoding="utf-8"))["steps"]
    return {
        f"tutorial.{step['id']}.{part}": {"ht": step[part], "at": ""}
        for step in steps
        for part in ("title", "description")
    }


def main() -> int:
    strict = "--strict" in sys.argv[1:]
    english = load(LANGUAGES / "english/ui.json")
    sources = {**english, **tour_entries()}
    errors = set()

    for path in sorted((ROOT / "src").rglob("*")):
        if path.suffix not in {".cpp", ".h", ".qml"}:
            continue
        for key in KEY_RE.findall(path.read_text(encoding="utf-8")):
            if key not in english and key not in IGNORED_KEYS:
                errors.add(f"{key}: used in {path.relative_to(ROOT).as_posix()} but missing from english/ui.json")

    untranslated = {}
    for path in sorted(LANGUAGES.glob("*/ui.json")):
        language = path.parent.name
        if language == "english":
            continue
        entries = load(path)
        for key, entry in entries.items():
            if key not in sources:
                errors.add(f"{language}: {key} is not in english/ui.json or the tour")
                continue
            want = fields(sources[key]["ht"])
            for part in ("ht", "at"):
                if entry.get(part) and fields(entry[part]) != want:
                    errors.add(f"{language}: {key} {part} has placeholders {fields(entry[part])}, English has {want}")
        missing = [k for k in sources if not entries.get(k, {}).get("ht") and not entries.get(k, {}).get("at")]
        if missing:
            untranslated[language] = missing

    for line in sorted(errors):
        print(line)
    for language, keys in untranslated.items():
        print(f"{language}: {len(keys)} strings have no translation and show in English")
        if strict:
            for key in keys:
                print(f"  {key}")
    return 1 if errors or (strict and untranslated) else 0


if __name__ == "__main__":
    sys.exit(main())
