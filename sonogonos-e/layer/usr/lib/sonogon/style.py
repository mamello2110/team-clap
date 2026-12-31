"""SonogonOS E의 작은 창(업데이트, 암호, 초기화 등)을 다른 창과 같은 모양으로. dress(app)만 부르면 됨"""
import subprocess

LIGHT = dict(bg='#F4F7F6', box='#FFFFFF', text='#16211F', dim='#8A9692', line='#D3DCD8', over='#EAF5F1', off='#E3E9E7')
DARK = dict(bg='#141D1B', box='#1F2A27', text='#EAF3EF', dim='#7F8C87', line='#33413C', over='#29403A', off='#232D2A')
SHEET = '''
QPushButton { background: %(box)s; color: %(text)s; border: 1px solid %(line)s; border-radius: 10px; padding: 7px 18px; min-height: 18px; }
QPushButton:hover { background: %(over)s; }
QPushButton:default, QPushButton:checked { background: #12A67C; color: #FFFFFF; border-color: #0F9A72; }
QPushButton:default:hover { background: #0F9A72; }
QPushButton:focus { border-color: #12A67C; }
QPushButton:disabled { background: %(off)s; color: %(dim)s; border-color: %(off)s; }
QLineEdit { background: %(box)s; color: %(text)s; border: 1px solid %(line)s; border-radius: 10px; padding: 7px 11px; }
QLineEdit:focus { border-color: #12A67C; }
QProgressBar { background: %(off)s; border: none; border-radius: 3px; min-height: 6px; max-height: 6px; }
QProgressBar::chunk { background: #12A67C; border-radius: 3px; }
'''


def is_dark():
    r = subprocess.run(['xfconf-query', '-c', 'xsettings', '-p', '/Net/ThemeName'], capture_output=True, text=True)
    return r.stdout.strip().endswith('-dark')


def dress(app, sheet=True):
    from PyQt6.QtGui import QColor, QPalette
    c = DARK if is_dark() else LIGHT
    app.setStyle('Fusion')
    p, R = QPalette(), QPalette.ColorRole
    for roles, name in (((R.Window,), 'bg'), ((R.Base, R.Button, R.ToolTipBase), 'box'), ((R.AlternateBase,), 'over'), ((R.WindowText, R.Text, R.ButtonText, R.ToolTipText), 'text'),
                        ((R.PlaceholderText,), 'dim'), ((R.Mid,), 'line')):
        for r in roles:
            p.setColor(r, QColor(c[name]))
    for r in (R.WindowText, R.Text, R.ButtonText):
        p.setColor(QPalette.ColorGroup.Disabled, r, QColor(c['dim']))
    for r in (R.Highlight, R.Link, R.Accent):
        p.setColor(r, QColor('#12A67C'))
    p.setColor(R.HighlightedText, QColor('#FFFFFF'))
    app.setPalette(p)
    if sheet:
        app.setStyleSheet(SHEET % c)
