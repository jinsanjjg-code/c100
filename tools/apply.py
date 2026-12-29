"""c100의 수정 사항을 원본 소스에 적용한다. 사용법: python tools/apply.py <소스 폴더>"""
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FXSOUND_URL = "https://github.com/fxsound2/fxsound-app.git"
FXSOUND_SHA = "7d854a228120aaa425f40215816bd79309d27cf9"
PLAYER = "source/ronaldo/88emu/88emuplayer"


def insert(path, anchor, text, before=False):
    source = path.read_text(encoding="utf-8")
    if text in source:
        return
    if source.count(anchor) != 1:
        sys.exit(f"{path}: 삽입 위치를 하나로 정할 수 없습니다: {anchor!r}")
    new = text + anchor if before else anchor + text
    path.write_text(source.replace(anchor, new), encoding="utf-8")


def fetch_fxsound(dest):
    if (dest / "dsp").exists():
        return
    dest.mkdir(parents=True, exist_ok=True)

    def git(*args):
        subprocess.run(["git", "-C", str(dest), *args], check=True)

    git("init", "-q")
    git("remote", "add", "origin", FXSOUND_URL)
    git("sparse-checkout", "set", "dsp", "audiopassthru")
    git("fetch", "-q", "--depth", "1", "--filter=blob:none", "origin", FXSOUND_SHA)
    git("checkout", "-q", "FETCH_HEAD")


def sources(fxsound, project):
    """vcxproj에 적힌 컴파일 목록. 장치 입출력 부분은 뺀다."""
    text = (fxsound / project).read_text(encoding="utf-8-sig")
    folder = Path(project).parent.as_posix()
    result = []
    for name in re.findall(r'<ClCompile Include="([^"]+)"', text):
        name = name.replace("\\", "/")
        if "AudioPassthru" in name or "sndDevices" in name:
            continue
        result.append(f'  "${{FXS}}/{folder}/{name}"')
    return "\n".join(result)


def cmake_block(fxsound):
    return f"""
# c100: FxSound DSP
set(FXS ${{CMAKE_SOURCE_DIR}}/fxsound)
add_library(fxdsp STATIC
{sources(fxsound, "dsp/DfxDsp.vcxproj")})
target_compile_definitions(fxdsp PRIVATE _LIB UNICODE _UNICODE PT_NON_MFC DSPSOFT_TARGET PT_DSP_BUILD=PT_DSP_DFX)
add_library(fxutil STATIC
{sources(fxsound, "audiopassthru/audiopassthru.vcxproj")})
target_compile_definitions(fxutil PRIVATE _LIB UNICODE _UNICODE)
foreach(t IN ITEMS fxdsp fxutil)
  target_include_directories(${{t}} PRIVATE ${{FXS}}/dsp/ptutil/include ${{FXS}}/dsp/include ${{FXS}}/audiopassthru/include)
  set_target_properties(${{t}} PROPERTIES CXX_STANDARD 17)
  target_compile_options(${{t}} PRIVATE /permissive /W0)
endforeach()
target_link_libraries(fxdsp PUBLIC fxutil advapi32 shell32 ole32 shlwapi version winmm user32)
target_sources(88emuplayer PRIVATE FxEnhancer.cpp FxEnhancer.h)
target_include_directories(88emuplayer PRIVATE ${{FXS}}/dsp/include ${{CMAKE_CURRENT_SOURCE_DIR}})
target_link_libraries(88emuplayer PRIVATE fxdsp)
"""


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    src = Path(sys.argv[1]).resolve()
    fxsound = src / "fxsound"
    fetch_fxsound(fxsound)

    player = src / PLAYER
    for name in ("FxEnhancer.h", "FxEnhancer.cpp"):
        shutil.copy(ROOT / "native/fxsound" / name, player / name)

    cmake = player / "CMakeLists.txt"
    if "# c100: FxSound DSP" not in cmake.read_text(encoding="utf-8"):
        with cmake.open("a", encoding="utf-8") as f:
            f.write(cmake_block(fxsound))

    processor = player / "Emu88Processor.cpp"
    insert(processor, '#include "88emuplayer/ui/Emu88Editor.h"\n', '#include "FxEnhancer.h"\n')
    insert(processor, "m_outputLimiter.prepare(_sampleRate);\n", "\t\tfxenh::prepare(_sampleRate);\n")
    # 출력 게인 뒤, 리미터 앞
    insert(processor, "_buffer.applyGain(outputGain());\n",
           "\t\tfxenh::process(_buffer.getWritePointer(0), _buffer.getWritePointer(1), _buffer.getNumSamples());\n")
    insert(processor, "return new Editor(*this);",
           "if(wrapperType == wrapperType_Standalone)\n\t\t\tfxenh::showWindow();\n\t\t", before=True)
    print("c100 수정 적용 완료")


if __name__ == "__main__":
    main()
