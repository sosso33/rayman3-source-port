"""langue.py : messages des outils de pack en français ou en anglais (même règle que port/r3_lang.h).

tr('texte français', 'English text') : français si la langue du système est le français, anglais sinon ;
R3_LANG=fr ou R3_LANG=en impose le choix.

EN: langue.py: messages of the pack tools in French or English (same rule as port/r3_lang.h).

tr('texte français', 'English text'): French if the system language is French, English otherwise; R3_LANG=fr or
R3_LANG=en forces the choice.
"""
import locale, os, subprocess, sys


def _langue():
    v = os.environ.get('R3_LANG')
    if v: return v
    if sys.platform == 'darwin':
        try:
            r = subprocess.run(['defaults', 'read', '-g', 'AppleLanguages'], capture_output=True, text=True)
            v = r.stdout.strip('( \n').split(',')[0].strip(' "\n)')
            if v: return v
        except OSError: pass
    return next((os.environ[k] for k in ('LC_ALL', 'LC_MESSAGES', 'LANG') if os.environ.get(k)), None) \
        or locale.getlocale()[0] or ''


FRANCAIS = _langue().lower().startswith('fr')


def tr(fr, en):
    return fr if FRANCAIS else en


def aide(doc):
    """Moitié d'une docstring bilingue (français, puis « EN: ») dans la langue choisie.
    EN: Half of a bilingual docstring (French, then "EN:") in the chosen language."""
    fr, _, en = doc.partition('\nEN: ')
    return (fr if FRANCAIS or not en else en).strip() + '\n'
