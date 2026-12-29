"""RML 파일에서 UI 요소 목록(id, 위치, 클래스, 그룹)을 뽑아 JSON으로 저장한다.

사용법: python tools/extract_ui_map.py <assets 폴더> <출력 json>
"""
import json
import re
import sys
from html.parser import HTMLParser
from pathlib import Path


class UiMap(HTMLParser):
    def __init__(self):
        super().__init__()
        self.stack = []
        self.elements = []

    def add(self, tag, attrs):
        a = dict(attrs)
        if tag in ("rml", "head", "link"):
            return
        style = a.get("style") or ""
        box = {k: float(v) for k, v in re.findall(r"(left|top|width|height):\s*(-?[\d.]+)dp", style)}
        group = next((g for _, g in reversed(self.stack) if g), None)
        self.elements.append({
            "tag": tag,
            "id": a.get("id"),
            "class": (a.get("class") or "").split(),
            "title": a.get("title"),
            "src": a.get("src"),
            "box_dp": box,
            "group": group,
        })

    def handle_starttag(self, tag, attrs):
        self.add(tag, attrs)
        classes = (dict(attrs).get("class") or "").split()
        group = next((c for c in classes if c.startswith("model")), None)
        self.stack.append((tag, group))

    def handle_startendtag(self, tag, attrs):
        self.add(tag, attrs)

    def handle_endtag(self, tag):
        while self.stack:
            if self.stack.pop()[0] == tag:
                break


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    assets, out = Path(sys.argv[1]), Path(sys.argv[2])
    files = sorted(assets.glob("*.rml"))
    if not files:
        sys.exit(f"RML 파일이 없습니다: {assets}")
    result = {}
    for path in files:
        parser = UiMap()
        parser.feed(path.read_text(encoding="utf-8"))
        result[path.name] = parser.elements
        print(f"{path.name}: {len(parser.elements)} elements")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, ensure_ascii=False, indent=1), encoding="utf-8")


if __name__ == "__main__":
    main()
