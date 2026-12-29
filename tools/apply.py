"""c100의 수정 사항을 원본 소스에 적용한다. 사용법: python tools/apply.py <소스 폴더>"""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def insert(path, anchor, text, before=False):
    source = path.read_text(encoding="utf-8")
    if text in source:
        return
    if source.count(anchor) != 1:
        sys.exit(f"{path}: 삽입 위치를 하나로 정할 수 없습니다: {anchor!r}")
    new = text + anchor if before else anchor + text
    path.write_text(source.replace(anchor, new), encoding="utf-8")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    src = Path(sys.argv[1])
    shutil.copytree(ROOT / "overlay", src, dirs_exist_ok=True)

    ui = src / "source/framework/juce/juceRmlUi"
    shutil.copy(ROOT / "native/panel3d.h", ui / "panel3d.h")
    component = ui / "juceRmlComponent.cpp"
    insert(component, '#include "RmlUi_Renderer_GL3.h"\n', '#include "panel3d.h"\n')
    insert(component, "GLenum err = glGetError();",
           "if (gl3)\n\t\t\tpanel3d::render(m_rmlContext, size.x, size.y);\n\n\t\t", before=True)
    print("c100 수정 적용 완료")


if __name__ == "__main__":
    main()
