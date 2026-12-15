"""Miami YTRadio companion for the FruitBasket phone."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / 'FruitBasket/sdk/layout'))

from phonekit import App, look
from phonekit.look import pt
from phonekit.ui import INT, TEXT, LP, bind_meter, bind_text, button, image, label, meter, row_nav, stack

ICON = ROOT.parent / 'assets/app-icon0.png'
app = App(
    name='Miami YTRadio', slug='miami_ytradio', glyph='APP_ICON_AI_ASSISTANT_SMALL',
    icon=str(ICON), author='tepaseointenso', version='2.1',
    description='Control your Miami YTRadio station and open its web player.',
    requires=[('Miami YTRadio', 'github.com/tepaseointenso/miami-ytradio')],
    **look.app_args(),
)
look.use(app, {0: 'Miami YTRadio'})


def text(name, slot, size, color, margin=4):
    return label(
        name, ' ', 'WIDGET_SUBHEADER_TEXT',
        LP(ha='HALIGN_CENTER', m=(pt(16), pt(margin), pt(16), 0)),
        size=pt(size), color=color, ellipsis=True, binding=bind_text(TEXT(slot)),
    )


@app.screen
def player():
    cover = image('IMG_Miami', app.picture(str(ICON), 256, fit=True),
                  LP(pt(94), pt(94), ha='HALIGN_CENTER', m=(0, pt(9), 0, 0)))
    transport = stack('ROW_Transport', [
        button('PREV', '◀◀', pt(72), pt(41), enabled=INT(4)),
        button('TOGGLE', '▶ Ⅱ', pt(100), pt(41), enabled=INT(4)),
        button('NEXT', '▶▶', pt(72), pt(41), enabled=INT(4)),
    ], LP(ha='HALIGN_CENTER', m=(0, pt(10), 0, 0)),
       horizontal=True, padding=pt(6), behaviors=[row_nav(restore=True)])
    settings = look.group('Controls', [
        look.cell('ROW_Volume', 'Vol.   − / +', value_binding=bind_text(TEXT(6)),
                  ev='VOLUME', adjust=True, enabled=INT(1)),
        look.cell('ROW_Shuffle', '↝', value_binding=bind_text(TEXT(7)), ev='SHUFFLE',
                  enabled=INT(1)),
        look.cell('ROW_Web', 'Web  ↗', value_binding=bind_text(TEXT(8)),
                  ev='WEB', enabled=INT(1), sep=False),
    ])
    progress = meter('METER_Track', pt(275), pt(3), binding=bind_meter(INT(0), INT(2)))
    return stack('STACK_Player', [
        cover, text('TXT_Track', 0, 22, look.INK),
        text('TXT_Artist', 1, 15, look.GRAY), text('TXT_State', 4, 13, look.LINK),
        stack('STACK_Progress', [progress], LP(ha='HALIGN_CENTER', m=(0, pt(10), 0, 0))),
        text('TXT_Time', 2, 12, look.GRAY),
        transport, stack('STACK_Settings', [settings], LP(m=(pt(15), pt(10), pt(15), 0))),
    ], LP(), padding=0)


if __name__ == '__main__':
    app.main()
