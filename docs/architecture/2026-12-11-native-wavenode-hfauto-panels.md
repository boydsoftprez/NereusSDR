# Native WaveNode and HF-Auto panels (2026.12.11)

The WaveNode and HF-Auto faces used to be imported Thetis `.dat` canvases
inside helper containers. Rebuilding a container reflowed those canvases, so
switching meters or resizing a pane could move the readouts and overlap the
buttons. The 2026.12.11 panels keep the same faces but move them into native
Nereus applets:

- `WaveNodeApplet` (`applet:wavenode`)
- `HfAutoApplet` (`applet:hfauto`)

Each helper container holds one applet entry. The face is captured once from
the shipped `.dat` and stored on the applet entry, so a restart rebuilds the
same layout without re-importing and without the legacy canvas reflow.

## Meter faces

- **Classic cross-needle** and **Modern round dial** are the two meter faces.
  Switching faces swaps only the two meter items; every other item keeps its
  position, size and z-order.
- The switch is presentation-only. It does not commit or re-show the container
  and does not change the pane/window size.
- Both faces use a separate numeric `RF / SWR / REF` item per side
  (`WaveNodeReadoutItem`) and separate `Amp-In` / `Amp-Out` text items at the
  bottom of each meter. The caption text and font are editable.

## Temperature

Celsius and Fahrenheit use the same rectangle per module. The selected unit is
shown; the other unit's bar and label stay hidden. Switching units changes the
value in place.

## Arranging

Right-click the WaveNode or HF-Auto face:

- **Arrange items** / **Finish arranging** toggles item editing.
- **Select item** lists the items under the face (Meter Left/Right, Numeric
  Left/Right, Amp-In/Amp-Out caption, temperature items, and so on). Selecting
  one makes it the item a click will grab, even when it lies inside a dial.
- In arrange mode every movable item draws a dashed outline and a lower-right
  grip. Drag the body to move, drag the grip to resize. The topmost item wins a
  click; the selected item wins over all others.

The container menu also offers **Arrange items** for these helper containers.
Geometry changes are written back to the captured face and persist.

## HF-Auto helper

`HFAuto_MMIO.exe` remains the MMIO/tuner bridge: it talks to the tuner, publishes
`QxG4.*`, and accepts the native panel's commands. It and the Palstar controller
run minimized/background; the native panel is the only visible HF-Auto UI. The
native panel starts the helper on first show.

## Build and imports

The Thetis `.dat` bridge is compiled as a post-build step next to
`NereusSDR.exe`. A `.dat` is imported only for a container with no items; an
existing face is never overwritten at startup.

The legacy `helper.wavenode_modern` and `meter.wavenodeModern` content is no
longer registered. Old workspaces that still contain the modern helper container
are cleaned up when the WaveNode style is selected.
