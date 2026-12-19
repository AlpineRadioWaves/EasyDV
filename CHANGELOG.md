# Changelog

## 0.5.0

- Holding 8 switches between VFO A and VFO B. Each has its own mode, frequency per mode, talkgroup, tones, power and
  other values, also after a restart. The top line says which one is in use.
- Holding 7 goes to the next power level.

## 0.4.1

- QUICK > 1 POWER walks all five levels, L-, L, M, M+ and H, as the mode's page does. It skipped L- and M+.
- The pictures show the radio's power levels. They showed the simulator's watts.

## 0.4.0

- Holding 0 opens RECENT, the stations heard last. It holds 50 instead of 12, and DSTAR, M17 and YSF are in it too. It
  shows the calls of the mode in use; on FM those of every mode.
- RECENT can be edited: OK on an entry adds or changes its call sign (saved as a contact, if there is room), talks to
  it, or deletes it or the whole list.
- Website: the DMR IDs tab writes call sign and first name from a RadioID.net file into the radio, and nothing else.
- Display > Theme: ORANGE, BLACK/WHITE (white on black) or WHITE/BLACK (black on white). Red and green still mark
  transmit, receive and a low battery.
- The language choice is gone from Display: the radio's screens are in English.
- LAST HEARD keeps the station on P25 and NXDN when its call ends.

## 0.3.2

- The battery charge stands in percent next to the battery at the top right, on every screen. It turns red at 15 %.

## 0.3.1

- The menus keep the new look whatever theme or highlight color is stored in the radio. Before, a stored theme (from
  another firmware, or set under Display) brought the old look back in the settings, the main menu and the talk target.
- Theme, highlight color, filled status bar and Home text color are gone from Display: the new look has its own colors.

## 0.3.0

- Holding Back switches between VFO and MEMORY (the stored channel). The VFO comes up in the same mode, on the
  frequency that mode had last. A channel with edits (`CH3*`) becomes the VFO with them, and the next hold goes back to
  the channel as it is stored. In a menu, holding Back only closes the menu.

## 0.2.1

- The settings (QUICK, then 0), the talk target list (hold # on DMR) and all other menus have the look of the side
  menu: strip, orange title, one card per row, white key row, capitals.
- Holding # outside of DMR, and on CHAN, ZONES and SETUP, says NOT IN USE.
- Messages are black on orange on every screen. One that needs two lines gets them and is no longer cut.

## 0.2.0

- D-STAR is written DSTAR, and the side menu is 8 pixels narrower.
- QUICK (the * key) has the look of the side menu. All four arrow keys work: they walk the tiles, and change a value
  after OK has opened it. P1 and P2 are left and right.
- New start screen.
- The base's pink style is gone. Settings, contacts and the other menus are black, gray and orange too.

## 0.1.0

- First build: side menu, every mode set from the Home screen, zone question when a channel is saved.
