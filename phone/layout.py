"""Miami YTRadio companion for the FruitBasket phone."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / 'FruitBasket/sdk/layout'))

from phonekit import App, look
from phonekit.look import pt
from phonekit.ui import (
    CENTER, FILL, INT, PAGE, TEXT, LP, bind_meter, bind_text, button, image, label, list_view, meter,
    page_link, panel, rect, row_nav, shown_if, stack,
)

PLAYER, QUEUE, WEB = range(3)
TABS = ('Radio', 'Cola', 'Web')
app = App(
    name='Miami YTRadio', slug='miami_ytradio', glyph='NOTIFICATION_HEADPHONES',
    author='tepaseointenso', version='2.1',
    description='Control your Miami YTRadio station and open its web player.',
    requires=[('Miami YTRadio', 'github.com/tepaseointenso/miami-ytradio')],
    **look.app_args(tabs=len(TABS)),
)
look.use(app, {PLAYER: 'Miami YTRadio', QUEUE: 'Cola / Queue', WEB: 'Miami Web'})


def footer():
    tabs = []
    for page, name in enumerate(TABS):
        active = (PAGE(), page)
        tabs.append(panel(f'TAB_{page}', [
            label('TXT_Idle', name, 'WIDGET_SUBHEADER_TEXT', CENTER(),
                  size=pt(14), color=look.GRAY, binding=shown_if(active, off=True)),
            label('TXT_Active', name, 'WIDGET_SUBHEADER_TEXT', CENTER(),
                  size=pt(14), color=look.INK, binding=shown_if(active)),
            rect('RECT_Active', color=look.LINK, lp=LP(pt(24), 5, ha='HALIGN_CENTER', va='VALIGN_BOTTOM'),
                 binding=shown_if(active)),
        ], LP(look.W // len(TABS), look.TAB_H), page_link(page)))
    bar = stack('ROW_Tabs', tabs, LP(ha='HALIGN_CENTER'), horizontal=True, padding=0,
                behaviors=[row_nav(restore=True)])
    return [panel('PAN_Footer', [rect('RECT_Footer', color=look.CELL, lp=FILL()), bar],
                  LP(h=look.TAB_H, va='VALIGN_BOTTOM'))]


app.footer_items = footer


def text(name, slot, size, color, margin=4):
    return label(
        name, ' ', 'WIDGET_SUBHEADER_TEXT',
        LP(ha='HALIGN_CENTER', m=(pt(16), pt(margin), pt(16), 0)),
        size=pt(size), color=color, ellipsis=True, binding=bind_text(TEXT(slot)),
    )


@app.screen
def player():
    artwork = panel('PAN_RadioArt', [
        rect('RECT_RadioArt', color=look.CELL, radius=pt(18), lp=FILL()),
        image('IMG_Headphones', 'NOTIFICATION_HEADPHONES', CENTER(pt(60), pt(60)), color=look.INK),
    ], LP(pt(92), pt(92), ha='HALIGN_CENTER', m=(0, pt(13), 0, 0)))
    toggle = label('TXT_Toggle', 'Play', 'WIDGET_HEADER_TEXT', CENTER(),
                   size=pt(14), color=look.INK, binding=bind_text(TEXT(5)))
    transport = stack('ROW_Transport', [
        button('PREV', '<<', pt(64), pt(41), enabled=INT(4), size=pt(17)),
        button('TOGGLE', '', pt(118), pt(41), enabled=INT(4), content=toggle),
        button('NEXT', '>>', pt(64), pt(41), enabled=INT(4), size=pt(17)),
    ], LP(ha='HALIGN_CENTER', m=(0, pt(10), 0, 0)),
       horizontal=True, padding=pt(6), behaviors=[row_nav(restore=True)])
    settings = look.group('Controls', [
        look.cell('ROW_Seek', '−15 s  /  +15 s', ev='SEEK', adjust=True, enabled=INT(5)),
        look.cell('ROW_Volume', 'Vol.   − / +', value_binding=bind_text(TEXT(6)),
                  ev='VOLUME', adjust=True, enabled=INT(1)),
        look.cell('ROW_Shuffle', 'Mix', value_binding=bind_text(TEXT(7)), ev='SHUFFLE',
                  enabled=INT(1), sep=False),
    ])
    progress = meter('METER_Track', pt(275), pt(3), binding=bind_meter(INT(0), INT(2)))
    return stack('STACK_Player', [
        artwork, text('TXT_Track', 0, 22, look.INK, margin=8),
        text('TXT_Artist', 1, 15, look.GRAY), text('TXT_State', 4, 13, look.LINK),
        stack('STACK_Progress', [progress], LP(ha='HALIGN_CENTER', m=(0, pt(10), 0, 0))),
        text('TXT_Time', 2, 12, look.GRAY),
        transport, stack('STACK_Settings', [settings], LP(m=(pt(15), pt(10), pt(15), 0))),
    ], LP(), padding=0)


@app.page(QUEUE)
def queue():
    paging = look.group('QueuePaging', [
        look.cell('ROW_QueuePage', '<<  /  >>', value_binding=bind_text(TEXT(9)),
                  ev='QUEUE_DELTA', adjust=True, enabled=INT(6), sep=False),
    ])
    return stack('STACK_Queue', [
        paging, list_view('LIST_Queue', rows=12, icons=['audio_play'], empty='Cola vacía / No tracks'),
    ], LP(), padding=pt(4))


@app.page(WEB)
def web():
    return look.group('WebControls', [
        look.cell('ROW_Web', 'Web  ↗', value_binding=bind_text(TEXT(8)),
                  ev='WEB', enabled=INT(1), sep=False),
    ])


if __name__ == '__main__':
    app.main()
