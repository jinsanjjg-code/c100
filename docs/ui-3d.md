# 88emuPlayer UI 3D 전환: 분석과 설계 (초안)

## 작업 원칙
- 모든 변경은 `c100`에서만 한다. `jinsanjjg-code/55`는 읽기 전용 원본이다.
- 2D와 조작이 같아야 한다: RML 요소 ID, 좌표, 히트 영역, 키보드 단축키, 이벤트 코드를 바꾸지 않는다.
- 대상 GPU: GeForce 8600 GS (OpenGL 3.3 / GLSL 3.30 이내).

## 원본 UI 구조 (55: source/ronaldo/88emu/88emuplayer)
| 영역 | 파일 |
| --- | --- |
| 메인 레이아웃 | `assets/emu88Player.rml`, `emu88Player.rcss` |
| 패널 동작, 입력, LED | `ui/Emu88EditorPanel.cpp`, `ui/Emu88EditorBindings.h` |
| LCD | `ui/Emu88EditorLcd.h` |
| 재생 목록 | `ui/Emu88EditorPlaylist.*` |
| 설정, 오디오/MIDI | `ui/Emu88EditorSettings.cpp`, `Emu88EditorAudioMidi.cpp`, `emu88PlayerSettings.rml/rcss` |
| 파트 에디터 | `ui/Emu88PartEditor.*`, `emu88PartEditor.rml/rcss` |
| 창, 스킨 | `ui/Emu88EditorWindows.*`, `Emu88EditorSkin.cpp` |
| 렌더러 | `source/framework/juce/juceRmlUi/RmlUi_Renderer_GL3.*` (GL2, JUCE, Metal도 있음) |

패널 이미지 16종: sc55, sc55mk2, sc55pc, sc88, sc88vl, sc88pro, sc88exp, sc8820, sc8850, sc880, cm32l, cm32p, cm64, mt32, mv30, proe.

## 메인 화면 요소
- 공통: 패널 배경, 재생 목록과 추가/재생/정지 버튼, LCD 2개, 전원 꺼짐 표시, 볼륨 노브, 장치 선택.
- SC-55/88 계열: 모드 버튼, 좌우 로커 버튼, Preview, 선택 LED, EFX LED.
- SC-8850: 패널 버튼, LED 버튼, F1-F4, VALUE 인코더.
- SC-880: 키, 램프 키, VALUE 다이얼, LCD 오버레이.
- CM/MT-32: MIDI 램프. MV-30: 기능 키와 방향 키. PRO-E: 뱅크/번호/어레인저 키, 비트 램프, 다이얼.

## 방식
- GL3 렌더러에 3D 패스를 추가한다. 직교 카메라를 써서 화면상 좌표를 2D와 같게 유지한다.
- RML 요소의 사각형에서 메시를 만든다. 누름은 Z축 이동, 히트 테스트는 기존 2D 그대로.
- 패널 PNG의 인쇄 글자는 알베도 텍스처로 쓰고, 홈과 돌출부는 노멀/깊이 맵으로 만든다.
- LCD 픽셀 출력은 그대로 텍스처로 쓰고 유리 반사만 얹는다.
- GL3를 못 쓰면 기존 2D로 동작한다.

## 재질 (초안, 실기 사진 대조 전)
| 요소 | 재질 |
| --- | --- |
| 본체 | 무광 도장 금속 |
| 버튼 | 반광 플라스틱 또는 고무 |
| 노브, 다이얼 | 플라스틱, 측면 널링 |
| LCD | 유리와 백라이트 |
| LED | 자체 발광 |

## 8600 GS 예산 (목표치, 실측 전)
삼각형 5만 이하, 드로콜 150 이하, 텍스처 64MB 이하, MSAA 최대 2x, 실시간 그림자 대신 구운 AO, 변화가 없으면 다시 그리지 않는다.

## 단계
1. SC-88Pro 패널 하나를 3D로 만들고 실기(8600 GS)에서 확인
2. 나머지 패널 15종
3. 재생 목록, 메뉴, 설정, 파트 에디터

## 완료 기준
- 모든 요소의 클릭, 드래그, 휠, 키 입력이 2D와 같다.
- 2D 스크린샷과 겹쳐 비교해 위치와 글자가 일치한다.

## 빌드 연결 (코드가 생기면 적용)
수정 파일은 `overlay/`에 원본과 같은 경로로 둔다. 워크플로의 55 체크아웃 뒤에 아래 단계를 넣고, 패키지 캐시 키의 `hashFiles`에 `overlay/**`를 추가한다.

```yaml
      - name: Apply c100 overlay
        if: steps.package.outputs.cache-hit != 'true' && hashFiles('overlay/**') != ''
        shell: pwsh
        run: Copy-Item -Path overlay\* -Destination src -Recurse -Force
```
