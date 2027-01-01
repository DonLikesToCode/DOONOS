#!/usr/bin/env python3
import os
import re
import shlex
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit


ROOT = Path(__file__).resolve().parents[2]
DOCS = ROOT / "docs"
FENCE = re.compile(r"(?ms)^```[^\n]*\n.*?^```[ \t]*$")
LINK = re.compile(r"!?\[[^\]]*\]\(([^)\s]+)(?:\s+[^)]*)?\)")
ROOT_LINK = re.compile(r"""link:\s*['"](/[^'"]*)['"]""")
SNIPPET = re.compile(r"(?ms)^```cpp\s+compile\s*\n(.*?)^```[ \t]*$")


def resolve_doc_path(source, target):
    parsed = urlsplit(target)
    path = unquote(parsed.path)
    if path.startswith("/DOONOS/"):
        path = path[len("/DOONOS/") :]
    elif path.startswith("/"):
        path = path[1:]
    elif path:
        path = str((source.parent / path).relative_to(DOCS))

    if not path:
        candidate = source
        return candidate if candidate.is_file() else None

    candidate = DOCS / path
    choices = [candidate]
    if not candidate.suffix:
        choices.extend((candidate.with_suffix(".md"), candidate / "index.md"))
    for choice in choices:
        if choice.is_file():
            return choice
    return None


def check_links():
    errors = []
    markdown_files = sorted(
        path for path in DOCS.rglob("*.md") if "node_modules" not in path.parts
    )
    for source in markdown_files:
        text = source.read_text(encoding="utf-8")
        text = FENCE.sub("", text)
        for match in LINK.finditer(text):
            target = match.group(1)
            if target.startswith(("http://", "https://", "mailto:", "data:")):
                continue
            if target.startswith("#"):
                continue
            if resolve_doc_path(source, target) is None:
                line = text.count("\n", 0, match.start()) + 1
                errors.append(f"{source.relative_to(ROOT)}:{line}: broken link {target}")

    config = DOCS / ".vitepress" / "config.mts"
    config_text = config.read_text(encoding="utf-8")
    for match in ROOT_LINK.finditer(config_text):
        if resolve_doc_path(DOCS / "index.md", match.group(1)) is None:
            line = config_text.count("\n", 0, match.start()) + 1
            errors.append(f"{config.relative_to(ROOT)}:{line}: broken route {match.group(1)}")

    if "base: '/DOONOS/'" not in config_text:
        errors.append("docs/.vitepress/config.mts: published base must remain /DOONOS/")
    workflow = (ROOT / ".github" / "workflows" / "docs.yml").read_text(encoding="utf-8")
    if "working-directory: docs" not in workflow:
        errors.append(".github/workflows/docs.yml: build must run from docs/")
    if "path: docs/.vitepress/dist" not in workflow:
        errors.append(".github/workflows/docs.yml: Pages artifact must be docs/.vitepress/dist")

    if errors:
        print("\n".join(errors), file=sys.stderr)
        return False
    print(f"Internal documentation links: checked {len(markdown_files)} Markdown files and navigation routes.")
    return True


PRELUDE = r'''
#include "doonos.h"
using namespace doonos;
using namespace doonos::control;
using namespace doonos::hardware;

struct Device {};
extern Device device;
Status configureMotor(void*, int8_t, const MotorConfiguration*);
Status writeMotorVoltage(void*, int8_t, float);
Status readMotorPosition(void*, int8_t, float*);
extern Motor leftFront;
extern Motor rightFront;
extern Controller primary;
extern Solenoid piston;
extern Trigger leftBumper;
extern Trigger rightBumper;
extern int state;
Status toggleSolenoid(void*);
Status clearIndicator(void*);
'''


def check_snippets():
    compiler = shlex.split(os.environ.get("CXX", "c++"))
    snippets = []
    for source in sorted(DOCS.rglob("*.md")):
        text = source.read_text(encoding="utf-8")
        for match in SNIPPET.finditer(text):
            line = text.count("\n", 0, match.start()) + 1
            snippets.append((source, line, match.group(1)))

    if not snippets:
        print("No C++ snippets marked for compilation.", file=sys.stderr)
        return False

    errors = []
    for source, line, snippet in snippets:
        unit = PRELUDE + "\nvoid documentation_snippet() {\n" + snippet + "\n}\n"
        result = subprocess.run(
            compiler + ["-std=c++17", "-I", str(ROOT / "include"), "-x", "c++", "-fsyntax-only", "-"],
            input=unit,
            text=True,
            capture_output=True,
            cwd=ROOT,
        )
        if result.returncode:
            errors.append(f"{source.relative_to(ROOT)}:{line}: C++ snippet failed:\n{result.stderr}")

    if errors:
        print("\n".join(errors), file=sys.stderr)
        return False
    print(f"Current public API snippets: compiled {len(snippets)} C++ examples.")
    return True


if __name__ == "__main__":
    ok = check_links() and check_snippets()
    sys.exit(0 if ok else 1)
