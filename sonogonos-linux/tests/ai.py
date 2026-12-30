"""소노곤 AI가 말을 맞게 알아듣는지 확인: python3 ai.py <usr/lib/sonogon/ai의 위치>   (SonogonOS 안에서. 아무것도 실제로 실행하지 않음)"""
import sys
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
loader = SourceFileLoader('ai', sys.argv[1]); ai = module_from_spec(spec_from_loader('ai', loader)); loader.exec_module(ai)
log = []
fake = lambda name: lambda *a, **k: log.append((name, *a, *k.values())) or name
for n in 'volume mute brightness radio mode wallpaper taskbar widget timer screenshot battery power call start open_web open_app'.split(): setattr(ai, n, fake(n))
CASES = [('다크 모드 켜줘', 'mode True'), ('다크모드로 바꿔줘', 'mode True'), ('다크 모드 꺼줘', 'mode False'), ('화이트 모드로 해줘', 'mode False'), ('밝은 모드', 'mode False'),
 ('소리 줄여줘', 'volume 10%-'), ('볼륨 30으로 해줘', 'volume 30%'), ('소리 50%', 'volume 50%'), ('소리 크게 해줘', 'volume 10%+'), ('소리 꺼줘', 'mute True'), ('음소거 해제', 'mute False'), ('음소거', 'mute True'),
 ('화면 밝기 70%로', 'brightness 70'), ('화면 좀 어둡게 해줘', 'brightness -15'), ('와이파이 꺼줘', 'radio 와이파이 False ?'), ('와이파이 켜줘', 'radio 와이파이 True'), ('블루투스 켜줄래?', 'radio 블루투스 True'),
 ('달력 위젯 추가해줘', 'widget 달력'), ('시계 위젯 넣어줘', 'widget 아날로그 시계'), ('배경화면 바꿔줘', 'wallpaper None'), ('배경화면 파란색으로 바꿔줘', 'wallpaper 파란'), ('배경 원래대로 바꿔줘', 'wallpaper 기본'),
 ('작업 표시줄 위로 옮겨줘', "taskbar p.location = 'top'"), ('작업표시줄 숨겨줘', "taskbar p.hiding = 'autohide'"), ('작업 표시줄 왼쪽으로', "taskbar p.location = 'left'"), ('작업표시줄 작게 해줘', 'taskbar p.height'),
 ('5분 타이머 맞춰줘', 'timer 300'), ('컴퓨터 초기화해줘', 'start 컴퓨터 초기화'), ('업데이트 확인해줘', 'start 소프트웨어 업데이트'), ('크롬 업데이트가 뭐야', None), ('비밀번호 바꿔줘', 'start 잠금과 암호'), ('암호 설정해줘', 'start 잠금과 암호'), ('화면 잠가줘', 'call 화면을 잠갔습니다'), ('네이버 비밀번호 바꾸는 방법', None), ('1시간 30분 뒤에 알려줘', None), ('화면 캡처해줘', 'screenshot'), ('스크린샷', 'screenshot'), ('화면 잠가줘', 'call 화면을 잠갔습니다.'),
 ('컴퓨터 꺼줘', 'power logoutAndShutdown ?'), ('컴퓨터 다시 시작해줘', 'power logoutAndReboot ?'), ('유튜브 열어줘', 'open_web'), ('크롬 켜줘', 'open_app 크롬 google-chrome'), ('계산기 열어줘', 'open_app 계산기'),
 ('구글에서 고양이 검색해줘', 'open_web "고양이" 검색 결과를 엽니다. https://www.google.com'), ('유튜브에서 뉴진스 검색', 'open_web "뉴진스" 검색 결과를 엽니다. https://www.youtube'), ('배터리 얼마나 남았어?', 'battery'), ('지금 몇 시야?', '지금은'), ('오늘 무슨 요일이야?', '오늘은'),
 # 실행하면 안 되고 AI로 가야 하는 말
 ('다크 모드가 눈에 좋아?', None), ('다크 모드 켜지 마', None), ('컴퓨터 끄지 마', None), ('컴퓨터 끄는 방법 알려줘', None), ('블루투스가 뭐야', None), ('와이파이가 왜 안 켜져?', None), ('파이썬으로 계산기 만들어줘', None),
 ('소리의 속도는 얼마야', None), ('시계의 역사', None), ('안녕', None), ('컴퓨터가 자꾸 꺼져요 어떻게 해야 하나요', None), ('배경화면에 어울리는 색 추천해줘', None), ('컴퓨터가 자꾸 꺼져', None), ('소리가 안 들려', None),
 ('마음을 열어주는 시 써줘', None), ('컴퓨터 끄면 안 돼', None), ('소리 끄지 말고 줄여줘', None), ('1시간에 60분이야?', None), ('다크 모드로 바꾸면 배터리 아껴?', None), ('와이파이 비밀번호 바꿔줘', None)]
bad = 0
for text, want in CASES:
    log.clear(); found = ai.understand(text); got = None
    if found:
        said = found[0](); got = ' '.join(map(str, log[0])) if log else said
        if found[1]: got += ' ?'
    ok = got is None if want is None else got is not None and (got.startswith(want.removesuffix(' ?')) and got.endswith(' ?') == want.endswith(' ?'))
    if not ok: bad += 1; print('틀림:', text, '| 나온 것:', got, '| 바란 것:', want)
print(f'{len(CASES) - bad}/{len(CASES)} 통과'); sys.exit(bool(bad))
