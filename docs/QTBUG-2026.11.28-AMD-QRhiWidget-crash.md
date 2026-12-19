# QTBUG draft — QRhiWidget D3D11 crash in amdxx64 during first frame

Status: ready to submit to https://bugreports.qt.io (project QTBUG, component
"Gui: RHI" / "Widgets: QRhiWidget"). Not yet filed.

## Title

QRhiWidget D3D11: first offscreen frame faults in amdxx64.dll inside
UpdateSubresource (AMD RX 9060 XT, Adrenalin 26.11.2)

## Environment

- Qt 6.12.0, MSVC 2022 64-bit, release build (`C:\Qt\6.12.0\msvc2022_64`).
- Windows 11, x64.
- AMD Radeon RX 9060 XT (RDNA 4, device 0x7590), driver 32.0.32029.2010
  (Adrenalin 26.11.2 WHQL, 2026-11-18, the latest available at the time).
  Hybrid system; the Intel UHD 770 iGPU is also present.
- The application also uses `Qt6::GuiPrivate` and QRhiWidget for its spectrum
  and meter surfaces.

## Summary

Starting the application with several QRhiWidgets in the main window crashes
inside the AMD D3D11 driver during the first offscreen frame. The faulting
call is `d3d11!CContext::TID3D11DeviceContext_UpdateSubresource_<1>` from
`QRhiD3D11::executeCommandBuffer`, reached from `QRhi::endOffscreenFrame` in
`QRhiWidget::paintEvent`.

The crash is timing-sensitive: it does not reproduce when the process runs
under cdb, with the D3D11 debug/validation layer (not installed), or with
added per-frame logging; at full speed it is deterministic (4/4 launches).

## Stack (from a full WER dump; symbols: Qt 6.12.0 PDBs + application PDBs)

```
amdxx64!boost::serialization::singleton<...>+0x675a4
amdxx64!boost::serialization::singleton<...>+0x6803
d3d11!CContext::TID3D11DeviceContext_UpdateSubresource_<1>+0x47b
Qt6Gui!QRhiD3D11::executeCommandBuffer+0xaad
Qt6Gui!QRhiD3D11::endOffscreenFrame+0xf4
Qt6Gui!QRhi::endOffscreenFrame+0x5b
Qt6Widgets!QRhiWidget::paintEvent+0xf9
NereusSDRLib!NereusSDR::SpectrumWidget::paintEvent+0x67
Qt6Widgets!QWidget::event+0x60f
Qt6Widgets!QApplicationPrivate::notify_helper+0x156
Qt6Widgets!QApplication::notify+0x161e
Qt6Core!QCoreApplication::notifyInternal2+0x101
Qt6Widgets!QWidgetPrivate::sendPaintEvent+0x2a
Qt6Widgets!QRhiWidget::event+0xca
...
Qt6Widgets!QWidgetPrivate::show_helper+0x2fd
Qt6Widgets!QWidgetPrivate::setVisible+0x61d
Qt6Widgets!QWidgetPrivate::showChildren+0x3fb
...
NereusSDRLib!NereusSDR::GuiSessionCoordinator::replace+0x4c6
NereusSDRLib!NereusSDR::GuiConnectionController::start+0x304
NereusSDR!main+...
```

Exception: `0xC0000005`, faulting module `amdxx64.dll`, offset `0x113954`.

## What the application does at that point

- The main window is shown during a GUI session replace. The spectrum widget
  is a QRhiWidget; its `initialize()` creates the D3D11 resources, queues a
  few `uploadStaticBuffer()` calls for a quad VBO and one
  `uploadTexture()` for the initial waterfall image, then `render()` draws.
- The crash occurs in `endOffscreenFrame()` of that first frame, in the
  UpdateSubresource issued by the resource update batch.
- The upload sizes were logged and were within their destinations:
  quad VBO 64 bytes into a 64-byte buffer; waterfall image at most the
  texture's pixel size. `QRhiBuffer::create()` / `QRhiTexture::create()`
  returned true.

## Reproduction notes

- The application is NereusSDR 2026.11.28 with the GPU path enabled
  (`NEREUS_GPU_SPECTRUM=ON`, `NEREUS_GPU_METERS=ON`).
- The same application with the GPU spectrum/instruments disabled (plain
  QWidget/QPainter path) runs indefinitely on this machine.
- A previous release (2026.11.27) using a single QRhiWidget spectrum and
  QRhiWidget meters runs on the same driver, so the trigger involves the newer
  widget mix/first-frame timing rather than "any QRhiWidget".
- Standalone tests that create one QRhiWidget and exercise GPU frames pass
  (`tst_painted_texture_widget`, `tst_bandwidth_filter_pane_gpu`,
  `tst_vfo_level_bar_gpu`, 18/18 GPU cases at the time).
- Switching `QT_WIDGETS_RHI_BACKEND` to `d3d12` or `opengl` did not help at
  full speed. `QT_D3D_NO_FLIP`, `QT_D3D_MAX_FRAME_LATENCY=1`,
  `QT_D3D_NO_VBLANK_THREAD`, `QT_D3D_NO_SUBALLOC` and
  `QT_D3D_STABLE_POWER_STATE` did not help.
- Deferring the first GPU paint until the top-level window is exposed, calling
  `rhi()->finish()` at the start of `initialize()` and in
  `releaseResources()`, and reducing the GPU instruments to spectrum-only did
  not help.

## Expected

The first offscreen frame completes and the widget presents, as it does on
the Intel UHD 770 iGPU on the same system.

## Actual

Access violation in the AMD D3D11 user-mode driver during the
UpdateSubresource for the first frame; the application exits with
`0xC0000005`.

## Attachments to provide

- The WER full dump (regenerate with
  `HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\NereusSDR.exe`,
  DumpType=2; the original 1.6 GB dump was removed after analysis).
- The release installer used (stable CPU build for comparison; GPU test build
  for the crash).
- The Qt 6.12.0 and Adrenalin 26.11.2 versions above.

## Workaround

Build and run with the GPU spectrum and GPU instruments disabled
(`NEREUS_GPU_SPECTRUM=OFF` on Windows); the application then renders the
spectrum/waterfall with QPainter and is stable.
