#!/usr/bin/env python3
"""what-check.py [-v]: which controls have no explanation (roadmap 593).

Every button, setting and sign tells what it does (WhatIsThis.qml): a resting
mouse or the ? of the Controls shows a sentence or two from WhatTexts.qml.
This lists the controls of mobile/qml that have none: a control with a word
or a name of its own that neither the table, a description for screen readers
nor PLAIN below explains. Exit 1 when there is one. A new control gets its
line in WhatTexts.qml in the same commit; PLAIN is only for words that say it
all (Close, Cancel) and for controls that are what they show (a digit, a
colour, the name of a radio).
"""
import glob, os, re, sys

here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONTROLS = {'AppButton', 'TopButton', 'SectionTab', 'AppComboBox', 'RadioRow', 'MaestroKey', 'Hit',
            'MacroButton', 'DspButton', 'LogButton', 'ChainSlider', 'FineSlider', 'AppSlider', 'RepeatButton', 'OnOff', 'Level', 'Choice',
            'TextSetting', 'PanSetting', 'PhoneLevel', 'ChainChoice', 'OffsetRow'}
# Parts the other controls are made of: explained where they are used.
PARTS = {'AppButton', 'TopButton', 'SectionTab', 'AppComboBox', 'AppSlider', 'FineSlider', 'RepeatButton', 'MacroButton', 'LongField',
         'PasswordField', 'AppTextField', 'MaestroKey', 'ModeButton', 'StepButton', 'ChooserPopup', 'WhatIsThis'}
WORDS = set('''close|cancel|ok|back|done|delete|remove|off|on|yes|no|rename|add|edit|copy|share|×|+|−|stop|clear|name|discard|keep|undo
save|next|got it|not now|later|try again|send|download|download the released build|km|mi|left|right|letters|abc|default|choose|change
delete all|delete it|remove it?|share adif|hide password|show password|settings|open|new|empty the field|keep the log|start|pause|play|listen
normal|weak|strong|wide|tight|small|large|system|every|none|all|both|speaker|bluetooth|download now|get it|connect|select|apply'''.replace('\n', '|').split('|'))

# Controls that are what they show, by file and objectName (or word): a digit,
# a colour, a name, the word of the setting beside them. The start page's radios
# and the tabs of Setup get their names in code: lanRadio, demoRadio, setupTab3.
# So do the live translation's choices: translateOriginals_true, in the table as translateOriginals.
PLAIN = {tuple(x.split('|')) for x in '''AddressDialog|addressKey
AddressDialog|addressAction
FrequencyDialog|delete
FrequencyDialog|tune
HzEditor|hzQuick
GeniusControls|geniusConfirmYes
RadioSetupPage|setupRiskyYes
RadioEditor|radioEditorAddress
LayoutCanvas|arrange:
CanvasBlock|edit:
ButtonGridBlock|bands
CwControls|clear the worked call
MacrosPanel|clear the worked call
RttyControls|textWorkedCall
RxControls|Toggle
DisplayControls|Slider
RadioSetupPage|Slider
EssbControls|essb_
EssbControls|low cut
EssbControls|ratio
MaestroStepLock|maestro
FilterChooser|filterAuto_
FilterChooser|level
RxControls|one step down
RxControls|one step up
AlertSetup|alertWhat_
ConnectPage|sim
RadioSetupPage|setupTab
TranslationSetup|_'''.split('\n')}


def bare(word):
    word = re.split(r'  |\s*%\d|\\n', word, maxsplit=1)[0]
    word = re.sub(r'[\s▾▸▴▲▼✓›…:.,]+$', '', word)
    return re.sub(r'^[\s☰‹]+', '', word).lower()


def table():
    s = open(f'{here}/qml/WhatTexts.qml', encoding='utf-8').read()
    names, files = set(), {}
    a, b = s.index('byName: ({'), s.index('byFile: ({')
    names.update(re.findall(r'^\s+"([^"]+)": \[', s[a:b], re.M))
    for name, body in re.findall(r'^        "([^"]+)": \{(.*?)^        \}', s[b:], re.M | re.S):
        files[name] = set(re.findall(r'^\s+"((?:[^"\\]|\\.)*)": qsTr', body, re.M))
    return names, files


def explained(names, words, name, said):
    if name and (name in names or re.split(r'[_:]', name)[0] in names or re.sub(r'\d+$', '', name) in names
                 or re.sub(r'(On|Off)$', '', name) in names
                 or re.sub(r'[_:]?[A-Z]?\d*$', '', name) in names):
        return True
    for w in map(bare, said):
        for k in words:
            if w == k or (k[0] == '~' and k[1:] in w) or (w.startswith(k) and w[len(k):len(k) + 1] in ' ,:'):
                return True
    return False


def controls(path):
    s = open(path, encoding='utf-8').read()
    for m in re.finditer(r'(?:^|[\s:{(])([A-Z][A-Za-z0-9]+)\s*\{', s):
        if m[1] not in CONTROLS or s[:m.start()].rstrip().endswith(('component', '//')):
            continue
        if re.search(r'component\s+\w+\s*:\s*$', s[max(0, m.start() - 60):m.start(1)]):
            continue
        i = j = m.end()
        depth, own = 1, []
        while j < len(s) and depth:
            c = s[j]
            depth += (c == '{') - (c == '}')
            j += 1
        # The control's own properties: its children's lines are taken out.
        body, d = [], 0
        for line in s[i:j].split('\n'):
            if d <= 0:
                body.append(line)
            code = re.sub(r'"(?:[^"\\]|\\.)*"|//.*$', '', line)
            d += code.count('{') - code.count('}')
        body = '\n'.join(body)
        name = re.search(r'objectName\s*:\s*[^"\n;]*"([^"]*)"', body)
        said = []
        for p in ('text', r'Accessible\.name', 'accessibleName', 'label', 'title'):
            for q in re.finditer(r'(?:^|[\s;{])' + p + r'\s*:\s*(.*(?:\n\s+[?:+].*)*)', body):
                said += re.findall(r'"((?:[^"\\]|\\.)*)"', q[1])
        said = [w for w in said if re.search(r'[A-Za-z]', re.sub(r'%\d|\\u\w+', '', w))]
        yield s.count('\n', 0, m.start(1)) + 1, m[1], name[1] if name else '', said, 'Accessible.description' in body


def main():
    names, files = table()
    everywhere = files.get('*', set())
    missing, total = [], 0
    for path in sorted(glob.glob(f'{here}/qml/*.qml')):
        file = os.path.basename(path)[:-4]
        if file in PARTS:
            continue
        for line, kind, name, said, described in controls(path):
            total += 1
            if described or not said and not name or explained(names, files.get(file, set()) | everywhere, name, said):
                continue
            if said and all(bare(w) in WORDS for w in said):
                continue
            if file == 'EssbControls' and any('essb_' + w in names for w in said):
                continue
            if (file, name) in PLAIN or any((file, bare(w)) in PLAIN or (file, bare(w.split(', ')[-1])) in PLAIN
                                             or (file, bare(re.sub(r'%\d\s*', '', w))) in PLAIN for w in said):
                continue
            missing.append(f'{file}.qml:{line}  {kind}  {name or "-"}  {" / ".join(said)[:70]}')
    print(f'what-check: {total} controls, {len(missing)} without an explanation')
    if missing and '-v' in sys.argv or len(missing) < 40:
        print('\n'.join('  ' + m for m in missing))
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main())
