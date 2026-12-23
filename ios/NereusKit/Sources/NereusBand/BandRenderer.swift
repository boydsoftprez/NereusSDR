// NereusSDR for iOS: draws the band in Metal: the spectrum, the waterfall, the strip, the scales and the Core's extras
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// 2026-10-28: J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex:
//   snapshot exact capture-row IDs in each in-flight time map.
// 2026-11-15: J.J. Boyd (KG4VCF), AI-assisted via Claude Code:
//   keep the grid and trace on the GPU between draws, and give each
//   label its own picture that moves with the view.
// 2026-11-17: J.J. Boyd (KG4VCF), AI-assisted via Claude Code:
//   leave the live trace, peak hold and extras out while
//   BandOverlays.liveSpectrumHidden (the recorder's past spectrum).
// 2026-11-17: J.J. Boyd (KG4VCF), AI-assisted via Claude Code:
//   the past spectrum drawn through the live trace's path (PR 808).
// 2026-12-23: Transverters (VHF0-VHF13): the frequency scale's labels at VHF do not
//   run together. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import CoreGraphics
import Foundation
import ImageIO
import Metal
import NereusMedia
import NereusModels
import os

/// Draws one pan's band (R-IOS-11, D7) into any Metal texture: a view's
/// drawable, or an offscreen texture for the tests.
///
/// It draws the Core's frame as the Core sent it (the trace and the
/// waterfall line are already calibrated, normalised and averaged) and the
/// Core's display extras as the Core computed them: the noise-floor line at
/// the datagram's floor, the active peak hold trace and the peak blobs at
/// their trace samples. A frame without its datagram keeps the extras last
/// drawn. Everything else (grid, trace colour and fill, palette, band plan,
/// scales) is the pan's own settings. Over them go the slices' markers
/// (``SliceMarkers``, D10); the flags are the screens' own, above the view.
///
/// The shaders ship as source and compile when the renderer is made, so
/// building needs no Metal toolchain.
public final class BandRenderer {
    /// Existing native amateur identity boundaries within this view.
    public static func bandEdgeHz(in coverage: BandCoverage) -> [Double] {
        DisplayBandEdges.frequencies(in: coverage)
    }

    public enum SetupError: Error, Equatable {
        case noDevice
        case shaderSourceMissing
        case pipeline
    }

    /// The shader source's resource path, inside the module's bundle.
    public static let shaderResource = "Band"
    public static let shaderSubdirectory = "Shaders"

    // The renderer's own colours.
    /// The desktop's workspace data ground, `kAppBg` `#08080a`
    /// (`src/gui/styles/WorkspacePalette.h:105`), which its workspace look
    /// draws under the spectrum, the waterfall and the 3D view
    /// (`WorkspacePreview::dataBackground(..., "app-bg")`,
    /// `src/gui/SpectrumWidget.cpp:7301`). The band's clear colour, the
    /// waterfall's dim and empty rows and the shader's uniform read it.
    static let background = SIMD4<Float>(8.0 / 255, 8.0 / 255, 10.0 / 255, 1) // kAppBg #08080a, src/gui/styles/WorkspacePalette.h:105 (the phone's copy and its upstream cite: ios/Shared/WorkspacePalette.swift appBg)
    /// The desktop's frequency-scale row, `#101520` (value from
    /// `src/gui/SpectrumWidget.cpp:4657`).
    static let scaleBackground = SIMD4<Float>(16.0 / 255, 21.0 / 255, 32.0 / 255, 1)
    static let gridColour = SIMD4<Float>(1, 1, 1, 0.12)
    /// The desktop's dBm labels, `#80A0B0` (value from
    /// `src/gui/SpectrumWidget.cpp:4807`).
    static let dbmLabelColour = SIMD4<Float>(128.0 / 255, 160.0 / 255, 176.0 / 255, 1)
    /// The desktop's grid text, yellow `#FFFF00` (value from
    /// `src/gui/SpectrumWidget.h:2656`).
    static let frequencyLabelColour = SIMD4<Float>(1, 1, 0, 1)
    static let stripLabelColour = SIMD4<Float>(1, 1, 1, 1)
    /// The desktop's noise-floor line, its own bright magenta `#FF40FF`
    /// (`SpectrumWidget.h` `m_noiseFloorColor`), and its value in yellow
    /// `#FFFF00` (value from `src/gui/SpectrumWidget.h:2869`).
    static let noiseFloorColour = SIMD4<Float>(1, 64.0 / 255, 1, 1)
    static let noiseFloorTextColour = SIMD4<Float>(1, 1, 0, 1)
    static let noiseFloorFastColour = SIMD4<Float>(200.0 / 255, 200.0 / 255, 200.0 / 255, 1)
    /// The desktop's Active Peak Hold trace, its own gold `#FFD700`
    /// (`SpectrumWidget.cpp` `DisplayActivePeakHoldColor`), and its fill
    /// between the hold and the live trace at 0.18 of it.
    static let peakHoldColour = SIMD4<Float>(1, 215.0 / 255, 0, 1)
    static let peakHoldFillAlpha: Float = 0.18
    /// The desktop's peak blob ring, `#FF4500`, and its value, `#7FFF00`
    /// (values from `src/gui/SpectrumWidget.cpp:792-797`).
    static let peakBlobColour = SIMD4<Float>(1, 69.0 / 255, 0, 1)
    static let peakBlobTextColour = SIMD4<Float>(127.0 / 255, 1, 0, 1)
    static let pausedDim = SIMD4<Float>(0, 0, 0, 0.45)
    /// The 3D scale's column, its left edge and its ticks, as JJ's board
    /// draws them: `#0A0A18` at 220 of 255, `#304050` and `#507080`.
    static let stackScaleBackground = SIMD4<Float>(10.0 / 255, 10.0 / 255, 24.0 / 255, 220.0 / 255)
    static let stackScaleEdge = SIMD4<Float>(48.0 / 255, 64.0 / 255, 80.0 / 255, 1)
    static let stackScaleTick = SIMD4<Float>(80.0 / 255, 112.0 / 255, 128.0 / 255, 1)
    static let spotColour = SIMD4<Float>(1, 1, 1, 1)
    /// The extras' line width, in points. The trace's is the pan's
    /// setting (``BandDisplaySettings/traceWidthPixels(scale:)``).
    static let extrasWidthPoints: CGFloat = 1
    /// A peak blob's ring: its radius and stroke, in points (values from
    /// `src/gui/SpectrumWidget.cpp:2034-2037`). Its value starts this far
    /// right of the blob's centre, its baseline this far above it
    /// (values from `src/gui/SpectrumWidget.cpp:4431`).
    static let blobRadiusPoints: CGFloat = 3
    static let blobStrokePoints: CGFloat = 1
    static let blobValueRightPoints: CGFloat = 5
    static let blobValueUpPoints: CGFloat = 6
    /// The active peak-hold trace's dashes and gaps, in widths of its line:
    /// the desktop's dashed pen, at least 1 wide (values from
    /// `src/gui/SpectrumWidget.cpp:4346-4347`, a dash 4 wide and a gap 2).
    static let peakHoldDashWidths: CGFloat = 4
    static let peakHoldGapWidths: CGFloat = 2
    /// The noise-floor line: dashed from its square marker, set in from the
    /// spectrum's left edge, to as far in from its right edge; the floor's
    /// value beside the marker, its top above the marker's. All in points
    /// (values from `src/gui/SpectrumWidget.cpp:4486-4502, 4528-4534`).
    static let noiseFloorInsetPoints: CGFloat = 40
    static let noiseFloorMarkerPoints: CGFloat = 8
    static let noiseFloorDashPoints: CGFloat = 2
    static let noiseFloorGapPoints: CGFloat = 2
    /// The dashes start this far along their pattern: a gap first.
    static let noiseFloorDashPhasePoints: CGFloat = 2
    static let noiseFloorValueRightPoints: CGFloat = 2
    static let noiseFloorValueUpPoints: CGFloat = 6
    /// The size of the values drawn on the spectrum (the floor's, bold, and
    /// each blob's dBm), in points (values from
    /// `src/gui/SpectrumWidget.cpp:4380, 4530-4531`).
    static let valuePoints: CGFloat = 11
    /// The fine grid: this many parts to a grid step, drawn in dots this
    /// long with gaps twice as long, in points (the desktop's dotted pen,
    /// value from `src/gui/SpectrumWidget.cpp:4094`).
    static let fineGridDivisions = 5
    static let fineGridDotPoints: CGFloat = 1
    static let fineGridGapPoints: CGFloat = 2
    /// The 0 dBm line's dashes and gaps, in points (the desktop's dashed
    /// pen, value from `src/gui/SpectrumWidget.cpp:4275`).
    static let zeroLineDashPoints: CGFloat = 4
    static let zeroLineGapPoints: CGFloat = 2
    /// The receive filter over the waterfall: the desktop's blue at 50 of 255.
    static let rxFilterOnWaterfall = SIMD4<Float>(0, 180.0 / 255, 216.0 / 255, 50.0 / 255)
    /// The classic peak hold: the trace's colour at this strength, dotted
    /// in dots one line wide with gaps two wide, the line three quarters
    /// of the trace's and at least 1 (values from
    /// `src/gui/SpectrumWidget.cpp:4241-4243`).
    static let peakHoldTraceAlpha: Float = 0.55
    static let classicHoldWidthShare: CGFloat = 0.75
    static let classicHoldGapWidths: CGFloat = 2
    /// The split's handle (JJ, 2026-09-26): a small ≡ at the left end of
    /// the frequency-scale row, inside it, marking the row a drag up or
    /// down moves. Its size and inset, in points, and its three bars.
    static let splitHandleSize = CGSize(width: 14, height: 10)
    static let splitHandleInsetPoints: CGFloat = 5
    static let splitHandleBarPoints: CGFloat = 2
    static let splitHandleColour = SIMD4<Float>(0.55, 0.60, 0.68, 1)
    /// The frequency labels' least spacing, in points.
    static let frequencyLabelSpacingPoints: CGFloat = 40

    public let device: any MTLDevice
    public let pixelFormat: MTLPixelFormat

    private let queue: any MTLCommandQueue
    /// The compiled shaders, shared by every renderer on the device.
    let library: any MTLLibrary
    /// Called with each frame's command buffer before anything is encoded
    /// in it: the tests hold a frame on the graphics processor with it.
    var commandBufferMade: ((any MTLCommandBuffer) -> Void)?
    private let colourPipeline: any MTLRenderPipelineState
    private let labelPipeline: any MTLRenderPipelineState
    private let waterfallPipeline: any MTLRenderPipelineState
    private let stackedPipeline: any MTLRenderPipelineState
    private let stackedLinePipeline: any MTLRenderPipelineState

    /// The 3D view's rows: levels in dBm, and each row's window from
    /// ``stackReferenceHz`` and its span.
    private var stackTexture: (any MTLTexture)?
    private var stackWindows: (any MTLTexture)?
    private var stackReferenceHz: Double = 0
    private var stackGeneration: UInt64?
    private var uploadedRows: UInt64 = 0

    private var waterfallTexture: (any MTLTexture)?
    /// Each waterfall row's coverage: its low edge from
    /// ``waterfallReferenceHz`` and its span, 0 where not known.
    private var coverageTexture: (any MTLTexture)?
    /// The frequency the rows' coverage is measured from, fixed while the
    /// texture lives so a row uploads once.
    private var waterfallReferenceHz: Double = 0
    private var waterfallGeneration: UInt64?
    private var uploadedLines: UInt64 = 0
    /// Row selection belongs to the frame in flight, like its vertex buffers. Never overwrite GPU-owned mapping.
    private var waterfallMapBuffers: [(any MTLBuffer)?] = Array(repeating: nil, count: BandRenderer.framesInFlight)
    private var waterfallMapRows: [UInt32] = []
    private var paletteTexture: (any MTLTexture)?
    private var paletteDrawn: StationCatalog.Palette??
    /// The phone's own gradient last drawn, nil while a catalogue palette is.
    private var customDrawn: [PaletteStop]?
    /// The colour under the waterfall's low level the palette was drawn with.
    private var lowColourDrawn: String?
    private var labelLayers: [String: LabelLayer] = [:]
    /// Each label's own picture, made once for its text and look and moved
    /// wherever the label goes: a pan or zoom draws no text again.
    private var labelGlyphs: [GlyphKey: LabelGlyph] = [:]
    static let labelGlyphsKept = 256
    /// The labels' widths, measured once for each text and look.
    private var labelWidths: [GlyphKey: CGFloat] = [:]
    static let labelWidthsKept = 1024
    /// The values drawn on the spectrum (the floor's, the blobs'), each a
    /// small texture made once for its text and kept while it is drawn.
    private var valueTextures: [ValueKey: ValueTexture] = [:]
    /// This frame's values and where each goes.
    private var valuesDrawn: [(key: ValueKey, origin: CGPoint)] = []
    static let valueTexturesKept = 64
    /// Vertex lists kept between frames so their storage is reused.
    private var underVertices: [ColourVertex] = []
    private var overVertices: [ColourVertex] = []
    private var tracePoints: [SIMD2<Float>] = []
    /// Where the grid's and the trace's vertices are built before they go
    /// to the graphics processor, kept so their storage is reused.
    private var builtVertices: [ColourVertex] = []
    /// The grid's vertices on the graphics processor, and what they were
    /// built for: built again only when that changes.
    private var gridVertices = KeptVertices()
    private var gridKey: GridKey?
    /// The trace and its fill on the graphics processor, and what they were
    /// built for: built again only for a new frame, view or look.
    private var traceVertices = KeptVertices()
    private var traceKey: TraceKey?
    /// Draws begun, for knowing when a kept buffer is free again.
    private var frameNumber: UInt64 = 0

    private struct GridKey: Equatable {
        var layout: BandLayout
        var geometry: BandGeometry
        var step: Double
        var spacingHz: Int
        var colours: [String]
    }

    /// Everything the trace and its fill are built from.
    private struct TraceKey: Equatable {
        /// Compared by its storage first, so the same frame costs nothing.
        var trace: [Float]
        var coverage: BandCoverage?
        var geometry: BandGeometry
        var colour: String
        var lineColour: String
        var fill: Bool
        var gradient: Bool
        var fillAlpha: Float
        var width: CGFloat
    }

    /// Vertices kept on the graphics processor between frames, drawn from
    /// their own buffer on every frame until what they show changes. New
    /// vertices go into a buffer no frame in flight draws from: one last
    /// drawn ``BandRenderer/framesInFlight`` frames ago or more, as the
    /// ring's buffers are reused.
    private struct KeptVertices {
        private var buffers: [(buffer: any MTLBuffer, drawnFrame: UInt64)] = []
        private var current: Int?
        private(set) var count = 0

        /// The buffer holding the vertices, nil when there are none.
        var buffer: (any MTLBuffer)? {
            current.map { buffers[$0].buffer }
        }

        /// Puts `vertices` in a free buffer, for frame `frame` to draw.
        mutating func store(_ vertices: [ColourVertex], frame: UInt64, device: any MTLDevice) {
            count = vertices.count
            guard !vertices.isEmpty else {
                current = nil
                return
            }
            let length = vertices.count * MemoryLayout<ColourVertex>.stride
            let held = current
            let free = buffers.indices.first { index in
                index != held && buffers[index].drawnFrame + UInt64(BandRenderer.framesInFlight) <= frame
            }
            let index: Int
            if let free, buffers[free].buffer.length >= length {
                index = free
            } else {
                // Grown with room to spare, so a busier frame does not reallocate.
                guard let made = device.makeBuffer(length: length * 3 / 2, options: .storageModeShared) else {
                    current = nil
                    count = 0
                    return
                }
                if let free {
                    buffers[free].buffer = made
                    index = free
                } else {
                    buffers.append((made, frame))
                    index = buffers.count - 1
                }
            }
            vertices.withUnsafeBytes { raw in
                if let base = raw.baseAddress {
                    buffers[index].buffer.contents().copyMemory(from: base, byteCount: raw.count)
                }
            }
            buffers[index].drawnFrame = frame
            current = index
        }

        /// Frame `frame` draws the vertices held.
        mutating func drawn(in frame: UInt64) {
            if let current {
                buffers[current].drawnFrame = frame
            }
        }
    }
    /// The rows new since the last frame, staged for a copy on the
    /// graphics processor (``RowUploads``): one staging buffer a frame in
    /// flight, reused round the ring as the vertex buffers are.
    private var stagingBuffers: [(any MTLBuffer)?] = Array(repeating: nil, count: BandRenderer.framesInFlight)
    /// Frames in a row each staging buffer has been far bigger than its
    /// frame needed: past ``RowUploads/oversizedFramesKept`` it goes, so a
    /// burst's memory is not held for good.
    private var stagingOversized = Array(repeating: 0, count: BandRenderer.framesInFlight)
    private var rowUploads = RowUploads()
    /// Each staging buffer's length, 0 where none is held (for the tests).
    var stagingBufferLengths: [Int] { stagingBuffers.map { $0?.length ?? 0 } }
    /// Vertex buffers reused round a ring, one pair per frame in flight.
    private var vertexBuffers: [(any MTLBuffer)?] = Array(repeating: nil, count: BandRenderer.framesInFlight * 2)
    private var ring = 0
    private let inFlight = DispatchSemaphore(value: BandRenderer.framesInFlight)
    /// Frames committed whose graphics have not finished.
    private let pending = OSAllocatedUnfairLock(initialState: 0)
    static let framesInFlight = 3
    /// The extras last drawn, kept for frames that come without theirs.
    public private(set) var heldExtras: DisplayExtras?
    /// Frames committed whose graphics have not finished: at
    /// ``framesInFlight`` a draw waits for one to finish.
    public var framesPending: Int {
        pending.withLock { $0 }
    }

    /// How long the last draw waited for a frame in flight to finish, in
    /// seconds: time the calling thread stood still.
    public private(set) var lastFrameWaitSeconds = 0.0

    /// What a label layer's text depends on: when it is unchanged, the
    /// layer is not drawn again.
    private struct LabelKey: Equatable {
        var rect: CGRect
        var scale: CGFloat
        var numbers: [Double]
        var plan: StationCatalog.BandPlan?

        init(rect: CGRect, scale: CGFloat, numbers: [Double], plan: StationCatalog.BandPlan? = nil) {
            self.rect = rect
            self.scale = scale
            self.numbers = numbers
            self.plan = plan
        }
    }

    /// A layer of labels: where it is, clipping its labels as a picture of
    /// its size would, and each label's own picture with its top-left.
    private struct LabelLayer {
        var key: LabelKey
        var rect: CGRect
        var placed: [PlacedGlyph]
    }

    private struct PlacedGlyph {
        var origin: CGPoint
        var size: CGSize
        var texture: any MTLTexture
        /// The pixels its ink can touch, in the target's pixels.
        var ink: CGRect = .null
    }

    /// One label's text and look.
    private struct GlyphKey: Hashable {
        var text: String
        var points: CGFloat
        var scale: CGFloat
        var colour: SIMD4<Float>
        var bold: Bool
    }

    /// A label's own picture: its measures, and its texture (nil where none could be made).
    private struct LabelGlyph {
        var glyph: BandLabels.Glyph
        var texture: (any MTLTexture)?
    }

    /// One value's text and look.
    struct ValueKey: Hashable {
        var text: String
        var colour: SIMD4<Float>
        var scale: CGFloat
        var bold = false
    }

    /// A value's texture, its size, and where its text's baseline and top
    /// sit in it, in pixels from its top.
    private struct ValueTexture {
        var size: CGSize
        var baseline: CGFloat
        var textTop: CGFloat
        var textLeft: CGFloat
        var texture: (any MTLTexture)?
    }

    struct ColourVertex {
        var position: SIMD2<Float>
        var colour: SIMD4<Float>
    }

    private var backgroundImageKey: String?
    private var backgroundImage: CGImage?
    private var backgroundTextureKey: String?
    private var backgroundTexture: (any MTLTexture)?

    private struct RectUniforms {
        var rect: SIMD4<Float>
        var viewport: SIMD2<Float>
    }

    private struct WaterfallUniforms {
        var rect: SIMD4<Float>
        var columns: UInt32
        var capacity: UInt32
        var count: UInt32
        var nextRow: UInt32
        var background: SIMD4<Float>
        /// The view's low edge from the reference and its span, in hertz.
        var view: SIMD4<Float>
    }

    /// A renderer for `device`, drawing into `pixelFormat` targets.
    public init(device: (any MTLDevice)? = MTLCreateSystemDefaultDevice(),
                pixelFormat: MTLPixelFormat = .bgra8Unorm) throws {
        guard let device, let queue = device.makeCommandQueue() else {
            throw SetupError.noDevice
        }
        self.device = device
        self.pixelFormat = pixelFormat
        self.queue = queue
        let library = try Self.library(for: device)
        self.library = library
        func pipeline(_ vertex: String, _ fragment: String) throws -> any MTLRenderPipelineState {
            let descriptor = MTLRenderPipelineDescriptor()
            descriptor.vertexFunction = library.makeFunction(name: vertex)
            descriptor.fragmentFunction = library.makeFunction(name: fragment)
            guard descriptor.vertexFunction != nil, descriptor.fragmentFunction != nil else {
                throw SetupError.pipeline
            }
            let attachment = descriptor.colorAttachments[0]
            attachment?.pixelFormat = pixelFormat
            // Every fragment is premultiplied.
            attachment?.isBlendingEnabled = true
            attachment?.sourceRGBBlendFactor = .one
            attachment?.sourceAlphaBlendFactor = .one
            attachment?.destinationRGBBlendFactor = .oneMinusSourceAlpha
            attachment?.destinationAlphaBlendFactor = .oneMinusSourceAlpha
            return try device.makeRenderPipelineState(descriptor: descriptor)
        }
        colourPipeline = try pipeline("bandColourVertex", "bandColourFragment")
        labelPipeline = try pipeline("bandRectVertex", "bandLabelFragment")
        waterfallPipeline = try pipeline("bandRectVertex", "bandWaterfallFragment")
        stackedPipeline = try pipeline("bandStackedVertex", "bandStackedFragment")
        stackedLinePipeline = try pipeline("bandStackedLineVertex", "bandStackedLineFragment")
    }

    /// The compiled shaders, one library a device. The source compiles the
    /// first time a band is drawn on the device; every renderer after that
    /// takes the library made then, so opening a band does not compile the
    /// shaders again on the main thread.
    private static let libraries = OSAllocatedUnfairLock<[UInt64: any MTLLibrary]>(uncheckedState: [:])

    static func library(for device: any MTLDevice) throws -> any MTLLibrary {
        try libraries.withLockUnchecked { kept in
            if let library = kept[device.registryID] {
                return library
            }
            let library = try device.makeLibrary(source: try shaderSource(), options: nil)
            kept[device.registryID] = library
            return library
        }
    }

    /// The shaders' source, as the package ships it.
    public static func shaderSource() throws -> String {
        guard let url = Bundle.module.url(forResource: shaderResource, withExtension: "metal",
                                          subdirectory: shaderSubdirectory) else {
            throw SetupError.shaderSourceMissing
        }
        return try String(contentsOf: url, encoding: .utf8)
    }

    /// Draws the band into `target`: `frame` (nil before the first), the
    /// waterfall's `history`, the Core's `extras` for this frame (nil when
    /// the frame came without them: the last ones stay) and the `overlays`.
    /// Presents `drawable` when given, and commits. `completed` runs, off the
    /// main thread, once the GPU has finished this draw. Returns the
    /// committed command buffer, or nil when the target is empty.
    @discardableResult
    public func draw(frame: DisplayFrame?, history: WaterfallHistory, stack: StackedTraceHistory? = nil,
                     extras: DisplayExtras?, overlays: BandOverlays, into target: any MTLTexture,
                     present drawable: (any MTLDrawable)? = nil,
                     completed: (@Sendable () -> Void)? = nil,
                     drawTime: (@Sendable (Double) -> Void)? = nil) -> (any MTLCommandBuffer)? {
        let size = CGSize(width: target.width, height: target.height)
        guard target.width > 0, target.height > 0 else {
            return nil
        }
        // At most three frames in flight, so a reused vertex buffer is free.
        let waitStart = CFAbsoluteTimeGetCurrent()
        inFlight.wait()
        lastFrameWaitSeconds = CFAbsoluteTimeGetCurrent() - waitStart
        guard let commandBuffer = queue.makeCommandBuffer() else {
            inFlight.signal()
            return nil
        }
        commandBufferMade?(commandBuffer)
        let semaphore = inFlight
        let pending = pending
        pending.withLock { $0 += 1 }
        // What this frame cost to draw: its encoding here, from after the
        // wait for a free frame, and the graphics' own time, so frames
        // queued behind others are not counted as slow (the 3D pacer).
        let encodeStart = CFAbsoluteTimeGetCurrent()
        let encodeSeconds = CPUSeconds()
        commandBuffer.addCompletedHandler { buffer in
            pending.withLock { $0 -= 1 }
            semaphore.signal()
            if let drawTime {
                let gpu = buffer.gpuEndTime > buffer.gpuStartTime ? buffer.gpuEndTime - buffer.gpuStartTime : 0
                drawTime(encodeSeconds.value + gpu)
            }
            completed?()
        }
        ring = (ring + 1) % Self.framesInFlight
        frameNumber &+= 1
        rowUploads.begin(with: stagingBuffers[ring])
        let settings = overlays.settings
        let layout = BandLayout(size: size, scale: overlays.scale, settings: settings)
        hold(extras, for: frame)
        let geometry = layout.spectrumGeometry(centerHz: overlays.centerHz, spanHz: overlays.spanHz,
                                               dbmRange: Self.scaleRange(settings, extras: heldExtras))
        syncWaterfall(history, referenceHz: overlays.centerHz - overlays.spanHz / 2)
        if settings.waterfallPaletteId == BandPalette.customPaletteId {
            syncPalette(custom: settings.customPalette, low: settings.waterfallLowColour)
        } else {
            syncPalette(overlays.palette, low: settings.waterfallLowColour)
        }
        // The 3D view, while the pan draws it and has rows to draw.
        let stacked = overlays.stacked.map { overlay in
            (overlay, StackedTraceGeometry(size: geometry.size, settings: settings,
                                           noiseFloorDbm: overlay.noiseFloor(settings), scale: geometry.dbmRange))
        }
        if stacked != nil, let stack {
            syncStack(stack, referenceHz: overlays.centerHz - overlays.spanHz / 2)
        }
        encodeRowUploads(commandBuffer)
        let labels = labelSets(layout: layout, geometry: geometry, overlays: overlays, stacked: stacked?.1)
        for (name, layer) in labels {
            syncLabels(name: name, key: layer.key, items: layer.items)
        }
        for name in labelLayers.keys where labels[name] == nil {
            labelLayers[name] = nil
        }

        let pass = MTLRenderPassDescriptor()
        pass.colorAttachments[0].texture = target
        pass.colorAttachments[0].loadAction = .clear
        pass.colorAttachments[0].storeAction = .store
        pass.colorAttachments[0].clearColor = MTLClearColor(red: Double(Self.background.x),
                                                            green: Double(Self.background.y),
                                                            blue: Double(Self.background.z), alpha: 1)
        guard let encoder = commandBuffer.makeRenderCommandEncoder(descriptor: pass) else {
            commandBuffer.commit()
            return nil
        }
        var viewport = SIMD2<Float>(Float(size.width), Float(size.height))

        // The frequency scale's row, then the waterfall.
        underVertices.removeAll(keepingCapacity: true)
        Self.addRect(layout.frequencyScale, Self.scaleBackground, to: &underVertices)
        Self.addSplitHandle(layout: layout, scale: overlays.scale, to: &underVertices)
        if settings.backgroundEnabled && stacked == nil {
            let colour = BandPalette.rgbaWithAlpha(settings.backgroundColour, fallback: Self.background)
            Self.addRect(layout.spectrum, colour, to: &underVertices)
        }
        drawColour(underVertices, slot: ring * 2, encoder: encoder, viewport: &viewport)
        if settings.backgroundEnabled && stacked == nil {
            drawBackground(settings, rect: layout.spectrum, encoder: encoder, viewport: viewport)
        }
        drawWaterfall(history, rect: layout.waterfall, view: BandCoverage(centerHz: overlays.centerHz, spanHz: overlays.spanHz),
                      lookBack: overlays.lookBackLines, axis: overlays.waterfallTimeAxis, periodMs: settings.waterfallPeriodMs,
                      scale: Double(overlays.scale), encoder: encoder, viewport: viewport)
        if let (overlay, stackGeometry) = stacked, let stack {
            drawStack(stack, overlay: overlay, geometry: stackGeometry, settings: settings, markers: overlays.markers,
                      view: BandCoverage(centerHz: overlays.centerHz, spanHz: overlays.spanHz), scale: overlays.scale,
                      target: size, encoder: encoder, viewport: viewport)
        }

        // The spectrum: grid, fill, trace, the Core's extras, the strip.
        // The grid and the trace are kept on the graphics processor between
        // frames and drawn in their turn between this frame's own vertices,
        // so the order, and so the picture, is as one list drawn whole.
        var over = overVertices
        overVertices = []
        over.removeAll(keepingCapacity: true)
        defer { overVertices = over }
        addWaterfallOverlays(layout: layout, geometry: geometry, settings: settings, markers: overlays.markers,
                             scale: overlays.scale, to: &over)
        let beforeGrid = over.count
        // In 3D the stack takes the flat spectrum's place: no grid, trace,
        // peak hold, zero line or extras over it.
        let flat = stacked == nil
        let drawsGrid = flat && settings.grid
        if drawsGrid {
            // The grid changes only with the view, the scale, its spacing and its colours: kept between frames.
            let key = GridKey(layout: layout, geometry: geometry, step: Self.gridStep(settings),
                              spacingHz: settings.frequencyGridSpacingHz,
                              colours: [settings.gridColour, settings.gridFineColour, settings.hGridColour])
            if gridKey != key {
                builtVertices.removeAll(keepingCapacity: true)
                addGrid(layout: layout, geometry: geometry, settings: settings, scale: overlays.scale,
                        to: &builtVertices)
                gridVertices.store(builtVertices, frame: frameNumber, device: device)
                gridKey = key
            }
            gridVertices.drawn(in: frameNumber)
        }
        if flat {
            let edgeColour = BandPalette.rgbaWithAlpha(settings.bandEdgeColour)
            let view = BandCoverage(centerHz: overlays.centerHz, spanHz: overlays.spanHz)
            for frequency in Self.bandEdgeHz(in: view) {
                Self.addRect(CGRect(x: geometry.x(forHz: frequency), y: layout.spectrum.minY,
                                    width: max(1, overlays.scale), height: layout.spectrum.height),
                             edgeColour, to: &over)
            }
        }
        // The recorder's past spectrum stands in for the live one.
        let live = !overlays.liveSpectrumHidden
        if flat, live, let hold = overlays.peakHold, hold.count > 1 {
            addPeakHold(hold, coverage: overlays.frameCoverage, geometry: geometry, settings: settings,
                        scale: overlays.scale, to: &over)
        }
        let beforeTrace = over.count
        var drawsTrace = false
        // The live trace, or while it is left out the recorder's past one,
        // drawn the same way: one drawing path for both (PR 808).
        let shownTrace: (trace: [Float], coverage: BandCoverage?)? = live
            ? frame.flatMap { $0.traceDbm.isEmpty ? nil : ($0.traceDbm, overlays.frameCoverage) }
            : overlays.pastTrace.flatMap { $0.count > 1 ? ($0, overlays.pastTraceCoverage) : nil }
        if flat, let shownTrace {
            // The trace changes with each frame the Core sends, about half
            // the draws: kept between frames until a new frame, view or look.
            let key = TraceKey(trace: shownTrace.trace, coverage: shownTrace.coverage, geometry: geometry,
                               colour: settings.traceColour, lineColour: settings.traceLineColourDrawn,
                               fill: settings.traceFill, gradient: settings.traceGradient,
                               fillAlpha: Self.fillAlpha(settings), width: settings.traceWidthPixels(scale: overlays.scale))
            if traceKey != key {
                builtVertices.removeAll(keepingCapacity: true)
                addTrace(shownTrace.trace, coverage: shownTrace.coverage, geometry: geometry, settings: settings,
                         scale: overlays.scale, to: &builtVertices)
                traceVertices.store(builtVertices, frame: frameNumber, device: device)
                traceKey = key
            }
            traceVertices.drawn(in: frameNumber)
            drawsTrace = true
        }
        if flat, settings.showZeroLine {
            addZeroLine(geometry: geometry, settings: settings, scale: overlays.scale, to: &over)
        }
        valuesDrawn.removeAll(keepingCapacity: true)
        if flat, live, let extras = heldExtras {
            addExtras(extras, frame: frame, coverage: overlays.frameCoverage, layout: layout, geometry: geometry,
                      settings: settings, scale: overlays.scale, to: &over)
        }
        if let (_, stackGeometry) = stacked, settings.showDbmScale {
            addStackScale(layout: layout, geometry: stackGeometry, step: Self.gridStep(settings), scale: overlays.scale,
                          to: &over)
        }
        if settings.bandPlanStrip {
            addStrip(overlays.bandPlan, layout: layout, geometry: geometry, scale: overlays.scale, to: &over)
        }
        if !overlays.markers.isEmpty {
            // With Slice Shadow on, the passband leans back on the surface
            // instead of lying flat over the spectrum; the waterfall's stays.
            addMarkers(overlays.markers, layout: layout, geometry: geometry, settings: settings, scale: overlays.scale,
                       flatPassband: !(stacked != nil && settings.threeDSliceShadow), to: &over)
        }
        addWaterfallZeroLine(layout: layout, geometry: geometry, settings: settings, markers: overlays.markers,
                             scale: overlays.scale, to: &over)
        if overlays.paused {
            Self.addRect(CGRect(origin: .zero, size: size), Self.pausedDim, to: &over)
        }
        let overBuffer = fillVertices(over, slot: ring * 2 + 1)
        drawColour(overBuffer, range: 0..<beforeGrid, encoder: encoder, viewport: &viewport)
        if drawsGrid {
            drawColour(gridVertices.buffer, range: 0..<gridVertices.count, encoder: encoder, viewport: &viewport)
        }
        drawColour(overBuffer, range: beforeGrid..<beforeTrace, encoder: encoder, viewport: &viewport)
        if drawsTrace {
            drawColour(traceVertices.buffer, range: 0..<traceVertices.count, encoder: encoder, viewport: &viewport)
        }
        drawColour(overBuffer, range: beforeTrace..<over.count, encoder: encoder, viewport: &viewport)

        drawLabels(target: size, encoder: encoder, viewport: viewport)
        drawValues(encoder: encoder, viewport: viewport)
        encoder.endEncoding()
        if let drawable {
            commandBuffer.present(drawable)
        }
        encodeSeconds.value = CFAbsoluteTimeGetCurrent() - encodeStart
        commandBuffer.commit()
        return commandBuffer
    }

    /// Forgets the held extras (a new session or a new endpoint).
    public func forgetExtras() {
        heldExtras = nil
    }

    /// A draw left out while the band cannot be seen: the frame's extras
    /// are held as a draw would hold them. Nothing else is kept from a
    /// draw, and the next one uploads every line put in since the last.
    public func skipDraw(frame: DisplayFrame?, extras: DisplayExtras?) {
        hold(extras, for: frame)
    }

    // MARK: The Core's extras

    private func hold(_ extras: DisplayExtras?, for frame: DisplayFrame?) {
        if let extras {
            if let frame, extras.endpointId != frame.endpointId || extras.contextGeneration != frame.contextGeneration {
                // Another endpoint's or an older context's: not this band's.
                return
            }
            heldExtras = extras
            return
        }
        if let held = heldExtras, let frame,
           held.endpointId != frame.endpointId || held.contextGeneration != frame.contextGeneration {
            // A new context: the old extras' samples no longer fit its trace.
            heldExtras = nil
        }
    }

    /// The Core's extras as the desktop draws its own: the peak-hold trace
    /// dashed in gold over the live trace, shaded down to it when its Fill
    /// is on; each peak blob a ring with its dBm beside it; the noise
    /// floor a dashed magenta line from a square marker, with its value.
    private func addExtras(_ extras: DisplayExtras, frame: DisplayFrame?, coverage: BandCoverage?, layout: BandLayout,
                           geometry: BandGeometry, settings: BandDisplaySettings, scale: CGFloat,
                           to vertices: inout [ColourVertex]) {
        if settings.activePeakHold, let hold = extras.peakHoldDbm, hold.count > 1 {
            let points = hold.indices.map { index in
                SIMD2<Float>(Float(Self.x(sample: index, of: hold.count, coverage: coverage, geometry: geometry)),
                             Float(Self.clampY(geometry.y(forDbm: Double(hold[index])), geometry)))
            }
            if settings.activePeakHoldFill, let trace = frame?.traceDbm, trace.count == hold.count {
                var shade = BandPalette.rgbaWithAlpha(settings.peakHoldColour, fallback: Self.peakHoldColour)
                shade.w = Self.peakHoldFillAlpha
                for index in 0..<(points.count - 1) {
                    let a = points[index]
                    let b = points[index + 1]
                    let belowA = Float(Self.traceY(trace[index], geometry))
                    let belowB = Float(Self.traceY(trace[index + 1], geometry))
                    for corner in [a, b, SIMD2(b.x, max(b.y, belowB)), a, SIMD2(b.x, max(b.y, belowB)),
                                   SIMD2(a.x, max(a.y, belowA))] {
                        vertices.append(ColourVertex(position: corner, colour: shade))
                    }
                }
            }
            // At least a point wide, as the desktop's pen is at least 1.
            let width = Float(max(settings.traceWidthPixels(scale: scale), scale))
            Self.addDashedPolyline(points, width: width, dash: width * Float(Self.peakHoldDashWidths),
                                   gap: width * Float(Self.peakHoldGapWidths),
                                   colour: BandPalette.rgbaWithAlpha(settings.peakHoldColour, fallback: Self.peakHoldColour),
                                   to: &vertices)
        }
        if settings.peakBlobs, let blobs = extras.peakBlobs {
            let traceSamples = frame?.traceDbm.count ?? extras.peakHoldDbm?.count ?? 0
            let radius = Float(Self.blobRadiusPoints * scale)
            let stroke = Float(max(1, Self.blobStrokePoints * scale))
            for blob in blobs where blob.traceSample >= 0 && blob.traceSample < traceSamples && blob.dbm.isFinite {
                let centre = SIMD2<Float>(Float(Self.x(sample: blob.traceSample, of: traceSamples, coverage: coverage,
                                                       geometry: geometry)),
                                          Float(Self.clampY(geometry.y(forDbm: Double(blob.dbm)), geometry)))
                Self.addRing(centre, radius: radius, stroke: stroke,
                             colour: BandPalette.rgbaWithAlpha(settings.peakBlobColour, fallback: Self.peakBlobColour),
                             to: &vertices)
                let key = ValueKey(text: Self.valueText(blob.dbm),
                                   colour: BandPalette.rgbaWithAlpha(settings.peakBlobTextColour,
                                                                     fallback: Self.peakBlobTextColour),
                                   scale: scale)
                let value = valueTexture(key)
                // Its text starts right of the centre, its baseline above it.
                let origin = CGPoint(x: CGFloat(centre.x) + Self.blobValueRightPoints * scale - value.textLeft,
                                     y: CGFloat(centre.y) - Self.blobValueUpPoints * scale - value.baseline)
                valuesDrawn.append((key, Self.clampOrigin(origin, size: value.size, within: layout,
                                                          geometry: geometry)))
            }
        }
        if settings.noiseFloorLine, let floor = extras.noiseFloorDbm, floor.isFinite {
            // The desktop's line width, and its fast colour for all three
            // while the floor is in fast attack.
            let fast = extras.noiseFloorFastAttack == true
            let lineWidth = max(1, CGFloat(Self.noiseFloorLineWidth(settings)) * scale)
            let y = Self.clampY(geometry.y(forDbm: Double(floor)), geometry).rounded(.down)
            let marker = Double(Self.noiseFloorMarkerPoints * scale).rounded()
            let inset = Double(Self.noiseFloorInsetPoints * scale).rounded()
            let left = Double(layout.spectrum.minX) + inset
            let right = Double(layout.spectrum.maxX) - inset
            let floorColour = fast
                ? BandPalette.rgbaWithAlpha(settings.noiseFloorFastColour, fallback: Self.noiseFloorFastColour)
                : BandPalette.rgbaWithAlpha(settings.noiseFloorColour, fallback: Self.noiseFloorColour)
            Self.addRect(CGRect(x: left, y: y - marker, width: marker, height: marker), floorColour, to: &vertices)
            Self.addDashesAcross(y: y, height: Double(lineWidth),
                                 from: left + Double(Self.noiseFloorDashPhasePoints * scale), to: right,
                                 dash: Double(Self.noiseFloorDashPoints * scale),
                                 gap: Double(Self.noiseFloorGapPoints * scale), colour: floorColour,
                                 to: &vertices)
            let key = ValueKey(text: Self.valueText(floor),
                               colour: fast ? floorColour
                                   : BandPalette.rgbaWithAlpha(settings.noiseFloorTextColour,
                                                               fallback: Self.noiseFloorTextColour),
                               scale: scale, bold: true)
            let value = valueTexture(key)
            // Its text starts right of the marker, its top above the marker's.
            // Accepted HTML: Text Position is kept but unused; the number
            // stays beside its box for fresh and existing clients alike.
            let origin = CGPoint(x: left + marker + Double(Self.noiseFloorValueRightPoints * scale) - Double(value.textLeft),
                                 y: y - marker - Double(Self.noiseFloorValueUpPoints * scale) - Double(value.textTop))
            valuesDrawn.append((key, Self.clampOrigin(origin, size: value.size, within: layout, geometry: geometry)))
        }
    }

    /// A value as the desktop's spectrum shows it: dBm to one decimal
    /// place (value from `src/gui/SpectrumWidget.cpp:4431, 4528`).
    static func valueText(_ dbm: Float) -> String {
        String(format: "%.1f", Double(dbm))
    }

    /// Keeps a value inside the spectrum, clear of the dBm scale.
    private static func clampOrigin(_ origin: CGPoint, size: CGSize, within layout: BandLayout,
                                    geometry: BandGeometry) -> CGPoint {
        let right = layout.dbmScale.minX - size.width
        let bottom = CGFloat(geometry.size.height) - size.height
        return CGPoint(x: max(0, min(origin.x, right)), y: max(0, min(origin.y, bottom)))
    }

    /// Where a trace sample's level falls, the foot for a missing one.
    private static func traceY(_ dbm: Float, _ geometry: BandGeometry) -> Double {
        dbm.isFinite ? clampY(geometry.y(forDbm: Double(dbm)), geometry) : Double(geometry.size.height)
    }

    // MARK: The slices' markers

    /// Each slice's marker in its turn, the selected slice's last (D10):
    /// the shaded passband in the spectrum above the strip and in the
    /// waterfall, its two edges there too, the centre line down the whole
    /// band, and the triangle under the slice's flag.
    private func addMarkers(_ markers: [SliceMarkers.Marker], layout: BandLayout, geometry: BandGeometry,
                            settings: BandDisplaySettings, scale: CGFloat, flatPassband: Bool = true,
                            to vertices: inout [ColourVertex]) {
        let width = Double(geometry.size.width)
        let spectrumBottom = Double(layout.strip.minY)
        let waterfall = layout.waterfall
        let shade = BandPalette.rgba(settings.passbandColour,
                                     alpha: Float(min(max(settings.passbandOpacity, 0), 1)))
        let edgeWidth = Double(SliceMarkers.edgeWidthPoints * scale)
        for marker in markers {
            if marker.foreign {
                addForeignMarker(marker, layout: layout, geometry: geometry, scale: scale,
                                 showEdges: settings.showRxPassband, to: &vertices)
                continue
            }
            let centreX = geometry.x(forHz: marker.centerHz)
            let lowX = geometry.x(forHz: marker.passbandHz.lowerBound)
            let highX = geometry.x(forHz: marker.passbandHz.upperBound)
            let fillLow = min(max(lowX, 0), width)
            let fillHigh = min(max(highX, 0), width)
            if settings.showRxPassband, marker.showsPassband, let shade, fillHigh > fillLow {
                if flatPassband {
                    Self.addRect(CGRect(x: fillLow, y: 0, width: fillHigh - fillLow, height: spectrumBottom), shade,
                                 to: &vertices)
                }
                Self.addRect(CGRect(x: fillLow, y: Double(waterfall.minY), width: fillHigh - fillLow,
                                    height: Double(waterfall.height)), shade, to: &vertices)
            }
            for edgeX in [lowX, highX] where settings.showRxPassband && edgeX >= 0 && edgeX <= width {
                let x = edgeX.rounded(.down)
                Self.addRect(CGRect(x: x, y: 0, width: edgeWidth, height: spectrumBottom), marker.style.edge,
                             to: &vertices)
                Self.addRect(CGRect(x: x, y: Double(waterfall.minY), width: edgeWidth, height: Double(waterfall.height)),
                             marker.style.edge, to: &vertices)
            }
            guard centreX >= 0, centreX <= width else {
                continue
            }
            let narrow = Double(SliceMarkers.narrowWithinPoints * scale)
            let lineWidth = Double((abs(centreX - lowX) <= narrow || abs(centreX - highX) <= narrow
                ? SliceMarkers.narrowLineWidthPoints : SliceMarkers.lineWidthPoints) * scale)
            Self.addRect(CGRect(x: centreX - lineWidth / 2, y: 0, width: lineWidth, height: Double(layout.size.height)),
                         marker.style.line, to: &vertices)
            let half = Float(SliceMarkers.triangleSize.width * scale / 2)
            let height = Float(SliceMarkers.triangleSize.height * scale)
            let top = Float(max(0, marker.triangleTopPoints * scale))
            let x = Float(centreX)
            for corner in [SIMD2<Float>(x - half, top), SIMD2(x + half, top), SIMD2(x, top + height)] {
                vertices.append(ColourVertex(position: corner, colour: marker.style.triangle))
            }
        }
    }

    /// Another device's slice (``ForeignSliceMarkers``): its two edges
    /// dashed grey in the spectrum and the waterfall, no shading, its
    /// centre line dashed down the whole band, and its triangle hollow.
    private func addForeignMarker(_ marker: SliceMarkers.Marker, layout: BandLayout, geometry: BandGeometry,
                                  scale: CGFloat, showEdges: Bool, to vertices: inout [ColourVertex]) {
        let width = Double(geometry.size.width)
        let spectrumBottom = Double(layout.strip.minY)
        let waterfall = layout.waterfall
        let edgeWidth = Double(SliceMarkers.edgeWidthPoints * scale)
        let edgeDash = Double(ForeignSliceMarkers.edgeDashPoints * scale)
        let edgeGap = Double(ForeignSliceMarkers.edgeGapPoints * scale)
        for hz in [marker.passbandHz.lowerBound, marker.passbandHz.upperBound] where showEdges {
            let edgeX = geometry.x(forHz: hz)
            guard edgeX >= 0, edgeX <= width else {
                continue
            }
            let x = edgeX.rounded(.down)
            Self.addDashes(x: x, width: edgeWidth, from: 0, to: spectrumBottom, dash: edgeDash, gap: edgeGap,
                           colour: marker.style.edge, to: &vertices)
            Self.addDashes(x: x, width: edgeWidth, from: Double(waterfall.minY), to: Double(waterfall.maxY),
                           dash: edgeDash, gap: edgeGap, colour: marker.style.edge, to: &vertices)
        }
        let centreX = geometry.x(forHz: marker.centerHz)
        guard centreX >= 0, centreX <= width else {
            return
        }
        let lineWidth = Double(SliceMarkers.lineWidthPoints * scale)
        Self.addDashes(x: centreX - lineWidth / 2, width: lineWidth, from: 0, to: Double(layout.size.height),
                       dash: Double(ForeignSliceMarkers.lineDashPoints * scale),
                       gap: Double(ForeignSliceMarkers.lineGapPoints * scale), colour: marker.style.line,
                       to: &vertices)
        let half = Float(SliceMarkers.triangleSize.width * scale / 2)
        let height = Float(SliceMarkers.triangleSize.height * scale)
        let top = Float(max(0, marker.triangleTopPoints * scale))
        let x = Float(centreX)
        let corners = [SIMD2<Float>(x - half, top), SIMD2(x + half, top), SIMD2(x, top + height)]
        for corner in corners {
            vertices.append(ColourVertex(position: corner, colour: marker.style.triangle))
        }
        // Hollow: the band's dark inside, the triangle shrunk about its
        // incentre so a ring of the colour stays at every side.
        let ring = Float(ForeignSliceMarkers.triangleRingPoints * scale)
        let sides = [corners[1] - corners[2], corners[2] - corners[0], corners[0] - corners[1]]
            .map { ($0 * $0).sum().squareRoot() }
        let perimeter = sides.reduce(0, +)
        let area = abs((corners[1].x - corners[0].x) * (corners[2].y - corners[0].y)
            - (corners[2].x - corners[0].x) * (corners[1].y - corners[0].y)) / 2
        let inradius = perimeter > 0 ? 2 * area / perimeter : 0
        if inradius > ring {
            let incentre = (corners[0] * sides[0] + corners[1] * sides[1] + corners[2] * sides[2]) / perimeter
            let shrink = (inradius - ring) / inradius
            for corner in corners {
                vertices.append(ColourVertex(position: incentre + (corner - incentre) * shrink,
                                             colour: ForeignSliceMarkers.triangleInside))
            }
        }
    }

    /// A column `width` wide at `x`, drawn from `top` to `bottom` in dashes
    /// `dash` long with `gap` left out between them.
    private static func addDashes(x: Double, width: Double, from top: Double, to bottom: Double, dash: Double,
                                  gap: Double, colour: SIMD4<Float>, to vertices: inout [ColourVertex]) {
        guard dash > 0, bottom > top else {
            return
        }
        var y = top
        while y < bottom {
            addRect(CGRect(x: x, y: y, width: width, height: min(dash, bottom - y)), colour, to: &vertices)
            y += dash + max(gap, 0)
        }
    }

    // MARK: The spectrum

    /// The band-plan strip as the desktop draws it (D79): each segment
    /// opaque in its colour dimmed by its licence class, a separator at
    /// its left edge, and a white dot at each of the plan's spots, mid-strip.
    private func addStrip(_ plan: StationCatalog.BandPlan?, layout: BandLayout, geometry: BandGeometry,
                          scale: CGFloat, to vertices: inout [ColourVertex]) {
        let rect = layout.strip
        guard rect.width > 0, rect.height > 0 else {
            return
        }
        let strip = BandPlanStrip(plan: plan, geometry: geometry, rightX: Double(rect.maxX))
        let separator = BandPlanStrip.separator
        let separatorColour = SIMD4<Float>(Float(separator.red) / 255, Float(separator.green) / 255,
                                           Float(separator.blue) / 255, Float(separator.alpha) / 255)
        let separatorWidth = max(1, scale.rounded())
        for piece in strip.pieces {
            guard let fill = BandPlanStrip.fill(colour: piece.colour, licence: piece.licence) else {
                continue
            }
            let colour = SIMD4<Float>(Float(fill.red) / 255, Float(fill.green) / 255, Float(fill.blue) / 255, 1)
            Self.addRect(CGRect(x: piece.lowX, y: rect.minY, width: piece.width, height: rect.height), colour,
                         to: &vertices)
            Self.addRect(CGRect(x: piece.lowX.rounded(.down), y: rect.minY, width: separatorWidth, height: rect.height),
                         separatorColour, to: &vertices)
        }
        let radius = Float(BandPlanStrip.spotRadiusPoints * Double(scale))
        let middle = Float(rect.midY)
        for x in strip.spotXs {
            Self.addDisc(SIMD2(Float(x), middle), radius: radius, colour: Self.spotColour, to: &vertices)
        }
    }

    /// The grid as the desktop draws it: the horizontal (dB) lines, the
    /// vertical lines at each frequency label, and between those, fine
    /// dotted lines at a fifth of the step, each in its own colour.
    private func addGrid(layout: BandLayout, geometry: BandGeometry, settings: BandDisplaySettings, scale: CGFloat,
                         to vertices: inout [ColourVertex]) {
        let width = max(1, scale.rounded(.down))
        let horizontal = BandPalette.rgbaWithAlpha(settings.hGridColour, fallback: Self.gridColour)
        let vertical = BandPalette.rgbaWithAlpha(settings.gridColour, fallback: Self.gridColour)
        let fine = BandPalette.rgbaWithAlpha(settings.gridFineColour, fallback: Self.gridColour)
        for level in geometry.dbmTicks(stepDb: Self.gridStep(settings)) {
            let y = geometry.y(forDbm: level).rounded(.down)
            Self.addRect(CGRect(x: 0, y: y, width: geometry.size.width, height: width), horizontal, to: &vertices)
        }
        let ticks = geometry.frequencyTicks(minimumSpacing: Double(Self.frequencyLabelSpacingPoints * scale), forcedStepHz: Double(settings.frequencyGridSpacingHz))
        let height = Double(layout.spectrum.height)
        for hz in ticks.ticks {
            let x = geometry.x(forHz: hz).rounded(.down)
            Self.addRect(CGRect(x: x, y: 0, width: width, height: layout.spectrum.height), vertical, to: &vertices)
        }
        guard ticks.stepHz > 0, fine.w > 0 else {
            return
        }
        let fineStep = ticks.stepHz / Double(Self.fineGridDivisions)
        let low = geometry.centerHz - geometry.spanHz / 2
        var hz = (low / fineStep).rounded(.up) * fineStep
        let dot = Double(Self.fineGridDotPoints * scale)
        while hz <= low + geometry.spanHz {
            let steps = (hz / ticks.stepHz)
            if abs(steps - steps.rounded()) > 1e-6 {
                Self.addDashes(x: geometry.x(forHz: hz).rounded(.down), width: Double(width), from: 0, to: height,
                               dash: dot, gap: Double(Self.fineGridGapPoints * scale), colour: fine, to: &vertices)
            }
            hz += fineStep
        }
    }

    /// The 0 dBm line across the spectrum, dashed, in the receive zero
    /// line's colour, when 0 dBm is on the scale.
    private func addZeroLine(geometry: BandGeometry, settings: BandDisplaySettings, scale: CGFloat,
                             to vertices: inout [ColourVertex]) {
        let y = geometry.y(forDbm: 0)
        guard y >= 0, y <= Double(geometry.size.height) else {
            return
        }
        let colour = BandPalette.rgbaWithAlpha(settings.rxZeroLineColour)
        Self.addDashesAcross(y: y.rounded(.down), height: Double(max(1, scale.rounded(.down))), from: 0,
                             to: Double(geometry.size.width), dash: Double(Self.zeroLineDashPoints * scale),
                             gap: Double(Self.zeroLineGapPoints * scale), colour: colour, to: &vertices)
    }

    /// Over the waterfall: its opacity (the band's background showing
    /// through), the active slice's receive filter as a band, and its zero
    /// line, as the pan's settings ask.
    private func addWaterfallOverlays(layout: BandLayout, geometry: BandGeometry, settings: BandDisplaySettings,
                                      markers: [SliceMarkers.Marker], scale: CGFloat,
                                      to vertices: inout [ColourVertex]) {
        let waterfall = layout.waterfall
        guard waterfall.height > 0 else {
            return
        }
        let opacity = min(max(settings.waterfallOpacityPercent, 0), 100)
        if opacity < 100 {
            var dim = Self.background
            dim.w = 1 - Float(opacity) / 100
            Self.addRect(waterfall, dim, to: &vertices)
        }
        guard let active = markers.last(where: { !$0.foreign }) else {
            return
        }
        if settings.showRxFilterOnWaterfall {
            let low = max(0, geometry.x(forHz: active.passbandHz.lowerBound))
            let high = min(Double(geometry.size.width), geometry.x(forHz: active.passbandHz.upperBound))
            if high > low {
                Self.addRect(CGRect(x: low, y: Double(waterfall.minY), width: high - low, height: Double(waterfall.height)),
                             Self.rxFilterOnWaterfall, to: &vertices)
            }
        }
    }

    /// The receive zero line down the waterfall at the active slice, over
    /// its marker's own line, as the pan's settings ask.
    private func addWaterfallZeroLine(layout: BandLayout, geometry: BandGeometry, settings: BandDisplaySettings,
                                      markers: [SliceMarkers.Marker], scale: CGFloat,
                                      to vertices: inout [ColourVertex]) {
        let waterfall = layout.waterfall
        guard settings.showRxZeroLineOnWaterfall, waterfall.height > 0,
              let active = markers.last(where: { !$0.foreign }) else {
            return
        }
        let x = geometry.x(forHz: active.centerHz)
        if x >= 0, x <= Double(geometry.size.width) {
            let width = Double(max(1, scale.rounded(.down)))
            Self.addRect(CGRect(x: x - width / 2, y: Double(waterfall.minY), width: width, height: Double(waterfall.height)),
                         BandPalette.rgbaWithAlpha(settings.rxZeroLineColour), to: &vertices)
        }
    }

    /// The classic peak hold: dotted, in the trace's colour at a little
    /// over half its strength, three quarters of the trace's width and at
    /// least a point.
    private func addPeakHold(_ hold: [Float], coverage: BandCoverage?, geometry: BandGeometry,
                             settings: BandDisplaySettings, scale: CGFloat, to vertices: inout [ColourVertex]) {
        let points = hold.indices.map { index in
            SIMD2<Float>(Float(Self.x(sample: index, of: hold.count, coverage: coverage, geometry: geometry)),
                         Float(Self.traceY(hold[index], geometry)))
        }
        var colour = BandPalette.rgba(settings.traceLineColourDrawn) ?? SIMD4(0.13, 0.83, 0.93, 1)
        colour.w = Self.peakHoldTraceAlpha
        let width = Float(max(scale, settings.traceWidthPixels(scale: scale) * Self.classicHoldWidthShare))
        Self.addDashedPolyline(points, width: width, dash: width, gap: width * Float(Self.classicHoldGapWidths),
                               colour: colour, to: &vertices)
    }

    /// The scale drawn: the settings' own. The grid following the noise
    /// floor is ``GridFloorTracker``'s, applied to the settings the band
    /// draws with, never per frame here.
    static func scaleRange(_ settings: BandDisplaySettings, extras: DisplayExtras?) -> ClosedRange<Double> {
        settings.scaleRange
    }

    /// The noise-floor line's width in points, the desktop's 1 to 5.
    static func noiseFloorLineWidth(_ settings: BandDisplaySettings) -> Double {
        let width = settings.noiseFloorLineWidth
        return width.isFinite ? min(max(width, 1), 5) : 1
    }

    /// The fill's opacity as the desktop reads its Fill Alpha: four tenths
    /// of it flat, the whole of it at the gradient's top.
    static func fillAlpha(_ settings: BandDisplaySettings) -> Float {
        let strength = Float(min(max(settings.traceFillOpacity.isFinite ? settings.traceFillOpacity : 0, 0), 1))
        return settings.traceGradient ? strength : strength * 0.4
    }

    private static func gridStep(_ settings: BandDisplaySettings) -> Double {
        settings.gridStepDb > 0 ? settings.gridStepDb : 10
    }

    /// Where sample `index` of `samples` sits across the view: at its own
    /// frequency when the frame covers other frequencies than the view (a
    /// pan or zoom ahead of the Core), else at its slice of the view.
    static func x(sample index: Int, of samples: Int, coverage: BandCoverage?, geometry: BandGeometry) -> Double {
        guard let coverage, coverage.spanHz > 0 else {
            return geometry.x(forTraceSample: index, traceSamples: samples)
        }
        return geometry.x(forHz: coverage.hz(forSample: index, samples: samples))
    }

    private func addTrace(_ trace: [Float], coverage: BandCoverage?, geometry: BandGeometry,
                          settings: BandDisplaySettings, scale: CGFloat, to vertices: inout [ColourVertex]) {
        let count = trace.count
        var points = tracePoints
        tracePoints = []
        points.removeAll(keepingCapacity: true)
        defer { tracePoints = points }
        for index in 0..<count {
            let value = trace[index]
            let y = value.isFinite ? Self.clampY(geometry.y(forDbm: Double(value)), geometry) : Double(geometry.size.height)
            points.append(SIMD2(Float(Self.x(sample: index, of: count, coverage: coverage, geometry: geometry)), Float(y)))
        }
        // Carry the ends to the edges of what the frame covers: the band's
        // edges, or, while the view is ahead of the Core, the frame's own
        // edges, leaving the rest of the view empty.
        if let first = points.first, let last = points.last {
            let low = coverage.map { geometry.x(forHz: $0.lowHz) } ?? 0
            let high = coverage.map { geometry.x(forHz: $0.highHz) } ?? Double(geometry.size.width)
            points.insert(SIMD2(Float(low), first.y), at: 0)
            points.append(SIMD2(Float(high), last.y))
        }
        // The fill keeps the fill's colour; the line takes its own once one
        // is chosen, and the fill's until then (the desktop's Trace Color
        // and Fill Color, SpectrumWidget::traceColor()).
        let colour = BandPalette.rgba(settings.traceColour) ?? SIMD4(0.13, 0.83, 0.93, 1)
        let lineColour = BandPalette.rgba(settings.traceLineColourDrawn) ?? colour
        if settings.traceFill {
            let bottom = Float(geometry.size.height)
            let fill = Self.fillAlpha(settings)
            // Flat, or the gradient: the whole strength at the spectrum's
            // top, nothing at its foot, so each vertex takes its height's share.
            let gradient = settings.traceGradient && bottom > 0
            let perPixel = gradient ? fill / bottom : 0
            var foot = colour
            foot.w = gradient ? 0 : fill
            var topA = foot
            var topB = foot
            for index in 0..<(points.count - 1) {
                let a = points[index]
                let b = points[index + 1]
                if gradient {
                    topA.w = max(0, fill - a.y * perPixel)
                    topB.w = max(0, fill - b.y * perPixel)
                }
                vertices.append(ColourVertex(position: a, colour: topA))
                vertices.append(ColourVertex(position: b, colour: topB))
                vertices.append(ColourVertex(position: SIMD2(a.x, bottom), colour: foot))
                vertices.append(ColourVertex(position: b, colour: topB))
                vertices.append(ColourVertex(position: SIMD2(b.x, bottom), colour: foot))
                vertices.append(ColourVertex(position: SIMD2(a.x, bottom), colour: foot))
            }
        }
        Self.addPolyline(points, width: Float(settings.traceWidthPixels(scale: scale)), colour: lineColour, to: &vertices)
    }

    // MARK: Labels

    private struct LabelSet {
        var key: LabelKey
        /// Built only when the key changed.
        var items: () -> [BandLabels.Item]
    }

    /// Each label layer's key, and how to build its labels when the key
    /// changed. The keys are cheap, so an unchanged band builds nothing.
    private func labelSets(layout: BandLayout, geometry: BandGeometry, overlays: BandOverlays,
                           stacked: StackedTraceGeometry? = nil) -> [String: LabelSet] {
        let scale = overlays.scale
        let settings = overlays.settings
        let range = [geometry.dbmRange.lowerBound, geometry.dbmRange.upperBound]
        var sets: [String: LabelSet] = [:]

        // The dBm scale, along the spectrum's right edge.
        let rect = layout.dbmScale
        if let stacked, rect.width > 0, rect.height > 0 {
            // In 3D the scale reads up the front row, from the floor.
            let step = Self.gridStep(settings)
            let key = LabelKey(rect: rect, scale: scale,
                               numbers: [stacked.floorDbm.rounded(), stacked.heightRangeDb, step,
                                         stacked.shape.ridge, geometry.size.height, 3])
            sets["a-dbm"] = LabelSet(key: key) {
                let half = BandLayout.labelPoints * scale * 0.6
                let arrows = layout.dbmArrows.maxY
                var lastY = CGFloat.infinity
                return stacked.scaleTicks(stepDb: step).compactMap { tick -> BandLabels.Item? in
                    let y = CGFloat(tick.y)
                    // Clear of the arrows, and of the label below it.
                    guard y >= arrows + half, y <= rect.height - half,
                          lastY - y >= BandLayout.labelPoints * scale * 1.2 else {
                        return nil
                    }
                    lastY = y
                    return BandLabels.Item(text: String(Int(tick.dbm.rounded())), x: rect.width - 3 * scale, y: y,
                                           alignment: .trailing, colour: Self.dbmLabelColour,
                                           points: BandLayout.labelPoints)
                }
            }
        } else if rect.width > 0, rect.height > 0 {
            let step = Self.gridStep(settings)
            sets["a-dbm"] = LabelSet(key: LabelKey(rect: rect, scale: scale, numbers: range + [step, geometry.size.height])) {
                let half = BandLayout.labelPoints * scale * 0.6
                // Every grid line is labelled while the labels have room;
                // in a short band only every second, third and so on.
                let pixelsPerStep = CGFloat(geometry.y(forDbm: geometry.dbmRange.upperBound - step))
                let every = max(1, Int((BandLayout.labelPoints * scale * 1.4 / max(pixelsPerStep, 1)).rounded(.up)))
                let ticks = geometry.dbmTicks(stepDb: step)
                // Under the arrow buttons at the scale's top, no labels.
                let arrows = layout.dbmArrows.maxY
                return ticks.enumerated().compactMap { offset, level -> BandLabels.Item? in
                    let y = CGFloat(geometry.y(forDbm: level))
                    guard offset % every == 0, y >= arrows + half, y <= rect.height - half else {
                        return nil
                    }
                    return BandLabels.Item(text: String(Int(level.rounded())), x: rect.width - 3 * scale, y: y,
                                           alignment: .trailing, colour: Self.dbmLabelColour,
                                           points: BandLayout.labelPoints)
                }
            }
        }

        // The frequency scale.
        let scaleRect = layout.frequencyScale
        let alignment = settings.frequencyLabelAlignment
        let textColour = BandPalette.rgbaWithAlpha(settings.gridTextColour, fallback: Self.frequencyLabelColour)
        if scaleRect.width > 0, scaleRect.height > 0, alignment != .off {
            let alignmentNumber = Double(FrequencyLabelAlignment.allCases.firstIndex(of: alignment) ?? 0)
            let key = LabelKey(rect: scaleRect, scale: scale,
                               numbers: [geometry.centerHz, geometry.spanHz, alignmentNumber, Double(settings.frequencyGridSpacingHz), Double(settings.frequencyScaleFontPoints)]
                                   + textColour.indices.map { Double(textColour[$0]) })
            sets["b-scale"] = LabelSet(key: key) {
                let ticks = geometry.frequencyTicks(minimumSpacing: Double(Self.frequencyLabelSpacingPoints * scale), forcedStepHz: Double(settings.frequencyGridSpacingHz))
                let points = CGFloat(settings.frequencyScaleFontPoints)
                let widest = ticks.ticks.last.map {
                    self.labelWidth(of: BandGeometry.frequencyLabel(hz: $0, stepHz: ticks.stepHz), points: points, scale: scale)
                } ?? 0
                let every = geometry.labelEvery(stepHz: ticks.stepHz, labelWidth: Double(widest), gap: Double(6 * scale))
                return ticks.ticks.compactMap { hz -> BandLabels.Item? in
                    guard every == 1 || Int64((hz / ticks.stepHz).rounded()) % Int64(every) == 0 else {
                        return nil
                    }
                    let text = BandGeometry.frequencyLabel(hz: hz, stepHz: ticks.stepHz)
                    let x = CGFloat(geometry.x(forHz: hz))
                    let width = self.labelWidth(of: text, points: CGFloat(settings.frequencyScaleFontPoints), scale: scale)
                    let gap = 3 * scale
                    // Where the text starts and ends for its alignment on the tick.
                    let (start, labelAlignment, anchor): (CGFloat, BandLabels.Alignment, CGFloat)
                    switch alignment {
                    case .left:
                        (start, labelAlignment, anchor) = (x - width - gap, .trailing, x - gap)
                    case .right:
                        (start, labelAlignment, anchor) = (x + gap, .leading, x + gap)
                    case .centre, .auto, .off:
                        (start, labelAlignment, anchor) = (x - width / 2, .centre, x)
                    }
                    // Clear of the split's handle at the row's left end.
                    guard start >= Self.splitHandleRect(layout: layout, scale: scale).maxX + 2 * scale,
                          start + width <= scaleRect.width else {
                        return nil
                    }
                    return BandLabels.Item(text: text, x: anchor, y: scaleRect.height / 2, alignment: labelAlignment,
                                           colour: textColour, points: CGFloat(settings.frequencyScaleFontPoints))
                }
            }
        }

        // The strip's segment names, where they fit.
        let stripRect = layout.strip
        if settings.bandPlanStrip, stripRect.width > 0, stripRect.height > 0 {
            let points = settings.bandPlanSize.labelPoints
            let key = LabelKey(rect: stripRect, scale: scale, numbers: [geometry.centerHz, geometry.spanHz, points],
                               plan: overlays.bandPlan)
            sets["c-strip"] = LabelSet(key: key) {
                let strip = BandPlanStrip(plan: overlays.bandPlan, geometry: geometry, rightX: Double(stripRect.maxX))
                return strip.pieces.compactMap { piece -> BandLabels.Item? in
                    let fitting = piece.text(scale: scale) { text in
                        self.labelWidth(of: text, points: points, scale: scale, bold: true) + 2 * scale
                            <= CGFloat(piece.width)
                    }
                    guard let text = fitting else {
                        return nil
                    }
                    return BandLabels.Item(text: text, x: CGFloat(piece.labelX), y: stripRect.height / 2,
                                           alignment: .centre, colour: Self.stripLabelColour, points: points,
                                           bold: true)
                }
            }
        }

        if overlays.paused {
            let pausedRect = CGRect(x: 0, y: 0, width: min(layout.size.width, 120 * scale), height: 24 * scale)
            sets["d-paused"] = LabelSet(key: LabelKey(rect: pausedRect, scale: scale, numbers: [])) {
                [BandLabels.Item(text: BandOverlays.pausedText, x: 8 * scale, y: pausedRect.height / 2,
                                 alignment: .leading, colour: Self.stripLabelColour, points: BandLayout.labelPoints)]
            }
        }
        return sets
    }

    /// Places a layer's labels when its key changed. Each label's picture
    /// is made the first time its text and look are drawn, then moved: a
    /// pan or zoom draws no text again, only labels new to the view. Each
    /// goes at the whole pixel its line starts at in a layer drawn whole,
    /// and the layer clips them, so the picture is the same. Where two
    /// labels' ink would overlap (a tight forced grid spacing), the layer is
    /// drawn whole as before: the graphics blend overlapping text with
    /// rounding a shade off Core Text's.
    private func syncLabels(name: String, key: LabelKey, items: () -> [BandLabels.Item]) {
        if let layer = labelLayers[name], layer.key == key {
            return
        }
        let rect = key.rect
        let width = Int(rect.width.rounded())
        let height = Int(rect.height.rounded())
        let layerRect = CGRect(x: rect.minX, y: rect.minY, width: CGFloat(width), height: CGFloat(height))
        guard width > 0, height > 0 else {
            labelLayers[name] = LabelLayer(key: key, rect: rect, placed: [])
            return
        }
        let labels = items()
        var used = Set<GlyphKey>()
        var placed: [PlacedGlyph] = []
        placed.reserveCapacity(labels.count)
        for item in labels {
            let glyphKey = GlyphKey(text: item.text, points: item.points, scale: key.scale, colour: item.colour,
                                    bold: item.bold)
            used.insert(glyphKey)
            let made = labelGlyph(glyphKey, keeping: used)
            guard let texture = made.texture else {
                continue
            }
            let origin = made.glyph.origin(for: item)
            let at = CGPoint(x: layerRect.minX + origin.x, y: layerRect.minY + origin.y)
            placed.append(PlacedGlyph(origin: at, size: CGSize(width: made.glyph.width, height: made.glyph.height),
                                      texture: texture, ink: made.glyph.ink.offsetBy(dx: at.x, dy: at.y)))
        }
        if Self.inkOverlaps(placed) {
            placed = wholeLayer(layerRect, scale: key.scale, items: labels).map { [$0] } ?? []
        }
        labelLayers[name] = LabelLayer(key: key, rect: layerRect, placed: placed)
    }

    /// Whether any two labels' ink would touch the same pixel.
    private static func inkOverlaps(_ placed: [PlacedGlyph]) -> Bool {
        for (index, glyph) in placed.enumerated() where !glyph.ink.isNull {
            for other in placed[(index + 1)...] where glyph.ink.intersects(other.ink) {
                return true
            }
        }
        return false
    }

    /// A layer's labels drawn together into one picture of its size.
    private func wholeLayer(_ rect: CGRect, scale: CGFloat, items: [BandLabels.Item]) -> PlacedGlyph? {
        let width = Int(rect.width)
        let height = Int(rect.height)
        // A new texture each time, so a frame still in flight keeps the old one.
        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .bgra8Unorm, width: width,
                                                                  height: height, mipmapped: false)
        descriptor.usage = .shaderRead
        guard let texture = device.makeTexture(descriptor: descriptor) else {
            return nil
        }
        let bytes = BandLabels.render(width: width, height: height, scale: scale, items: items)
        bytes.withUnsafeBytes { raw in
            if let base = raw.baseAddress {
                texture.replace(region: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0, withBytes: base,
                                bytesPerRow: width * 4)
            }
        }
        return PlacedGlyph(origin: rect.origin, size: rect.size, texture: texture)
    }

    /// The picture of a label `key`, made the first time it is drawn. Past
    /// ``labelGlyphsKept`` only the ones in `kept` stay; a layer already
    /// placed holds its own pictures.
    private func labelGlyph(_ key: GlyphKey, keeping kept: Set<GlyphKey>) -> LabelGlyph {
        if let made = labelGlyphs[key] {
            return made
        }
        if labelGlyphs.count >= Self.labelGlyphsKept {
            labelGlyphs = labelGlyphs.filter { kept.contains($0.key) }
        }
        let glyph = BandLabels.glyph(key.text, points: key.points, scale: key.scale, colour: key.colour,
                                     bold: key.bold)
        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .bgra8Unorm, width: glyph.width,
                                                                  height: glyph.height, mipmapped: false)
        descriptor.usage = .shaderRead
        let texture = device.makeTexture(descriptor: descriptor)
        glyph.bytes.withUnsafeBytes { raw in
            if let base = raw.baseAddress {
                texture?.replace(region: MTLRegionMake2D(0, 0, glyph.width, glyph.height), mipmapLevel: 0,
                                 withBytes: base, bytesPerRow: glyph.width * 4)
            }
        }
        var made = LabelGlyph(glyph: glyph, texture: texture)
        // The texture holds the pixels now.
        made.glyph.bytes = []
        labelGlyphs[key] = made
        return made
    }

    /// The width `text` takes in a look, in pixels, measured once.
    private func labelWidth(of text: String, points: CGFloat, scale: CGFloat, bold: Bool = false) -> CGFloat {
        let key = GlyphKey(text: text, points: points, scale: scale, colour: SIMD4(1, 1, 1, 1), bold: bold)
        if let width = labelWidths[key] {
            return width
        }
        if labelWidths.count >= Self.labelWidthsKept {
            labelWidths.removeAll(keepingCapacity: true)
        }
        let width = BandLabels.width(of: text, points: points, scale: scale, bold: bold)
        labelWidths[key] = width
        return width
    }

    /// Each layer's labels in turn, clipped to the layer.
    private func drawLabels(target: CGSize, encoder: any MTLRenderCommandEncoder, viewport: SIMD2<Float>) {
        let targetWidth = Int(target.width)
        let targetHeight = Int(target.height)
        var clipped = false
        for name in labelLayers.keys.sorted() {
            guard let layer = labelLayers[name], !layer.placed.isEmpty else {
                continue
            }
            let left = max(0, min(Int(layer.rect.minX.rounded()), targetWidth))
            let top = max(0, min(Int(layer.rect.minY.rounded()), targetHeight))
            let right = max(left, min(Int(layer.rect.maxX.rounded()), targetWidth))
            let bottom = max(top, min(Int(layer.rect.maxY.rounded()), targetHeight))
            guard right > left, bottom > top else {
                continue
            }
            encoder.setScissorRect(MTLScissorRect(x: left, y: top, width: right - left, height: bottom - top))
            clipped = true
            encoder.setRenderPipelineState(labelPipeline)
            for glyph in layer.placed {
                var uniforms = RectUniforms(rect: Self.vector(CGRect(origin: glyph.origin, size: glyph.size)),
                                            viewport: viewport)
                encoder.setVertexBytes(&uniforms, length: MemoryLayout<RectUniforms>.stride, index: 0)
                encoder.setFragmentTexture(glyph.texture, index: 0)
                encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
            }
        }
        if clipped {
            encoder.setScissorRect(MTLScissorRect(x: 0, y: 0, width: targetWidth, height: targetHeight))
        }
    }

    /// `key`'s value texture, made the first time the text is drawn. The
    /// textures kept are few: past ``valueTexturesKept`` the ones not
    /// drawn this frame go.
    private func valueTexture(_ key: ValueKey) -> ValueTexture {
        if let kept = valueTextures[key] {
            return kept
        }
        if valueTextures.count >= Self.valueTexturesKept {
            let drawn = Set(valuesDrawn.map(\.key))
            valueTextures = valueTextures.filter { drawn.contains($0.key) }
        }
        let pad = 2 * key.scale
        let width = Int((BandLabels.width(of: key.text, points: Self.valuePoints, scale: key.scale, bold: key.bold)
            + 2 * pad).rounded(.up))
        let height = Int((Self.valuePoints * key.scale * 1.4).rounded(.up))
        // Where BandLabels puts the baseline to centre the glyphs on the middle.
        let metrics = BandLabels.verticalMetrics(of: key.text, points: Self.valuePoints, scale: key.scale,
                                                 bold: key.bold)
        let baseline = (CGFloat(height) / 2 + (metrics.ascent - metrics.descent) / 2).rounded()
        var texture: (any MTLTexture)?
        if width > 0, height > 0 {
            let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .bgra8Unorm, width: width,
                                                                      height: height, mipmapped: false)
            descriptor.usage = .shaderRead
            texture = device.makeTexture(descriptor: descriptor)
            let item = BandLabels.Item(text: key.text, x: pad, y: CGFloat(height) / 2, alignment: .leading,
                                       colour: key.colour, points: Self.valuePoints, bold: key.bold)
            let bytes = BandLabels.render(width: width, height: height, scale: key.scale, items: [item])
            bytes.withUnsafeBytes { raw in
                if let base = raw.baseAddress {
                    texture?.replace(region: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0, withBytes: base,
                                     bytesPerRow: width * 4)
                }
            }
        }
        let value = ValueTexture(size: CGSize(width: width, height: height), baseline: baseline,
                                 textTop: baseline - metrics.ascent, textLeft: pad, texture: texture)
        valueTextures[key] = value
        return value
    }

    private func drawValues(encoder: any MTLRenderCommandEncoder, viewport: SIMD2<Float>) {
        for value in valuesDrawn {
            guard let kept = valueTextures[value.key], let texture = kept.texture else {
                continue
            }
            let origin = CGPoint(x: value.origin.x.rounded(), y: value.origin.y.rounded())
            var uniforms = RectUniforms(rect: Self.vector(CGRect(origin: origin, size: kept.size)), viewport: viewport)
            encoder.setRenderPipelineState(labelPipeline)
            encoder.setVertexBytes(&uniforms, length: MemoryLayout<RectUniforms>.stride, index: 0)
            encoder.setFragmentTexture(texture, index: 0)
            encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
        }
    }

    // Native background fill -> picture -> grid -> trace ordering follows
    // SpectrumWidget::paintSpectrumBackground; aspect fill stays in device pixels.
    private func drawBackground(_ settings: BandDisplaySettings, rect: CGRect,
                                encoder: any MTLRenderCommandEncoder, viewport: SIMD2<Float>) {
        let path = settings.backgroundImagePath
        guard !path.isEmpty, rect.width > 0, rect.height > 0 else { return }
        if backgroundImageKey != path {
            backgroundImageKey = path
            backgroundTextureKey = nil
            backgroundImage = CGImageSourceCreateWithURL(BandBackgroundPicture.url(forStored: path) as CFURL, nil)
                .flatMap { CGImageSourceCreateImageAtIndex($0, 0, nil) }
        }
        guard let image = backgroundImage else { return }
        let width = max(1, Int(rect.width.rounded()))
        let height = max(1, Int(rect.height.rounded()))
        let key = "\(path)|\(width)|\(height)|\(settings.backgroundOpacityPercent)"
        if backgroundTextureKey != key {
            backgroundTextureKey = key
            backgroundTexture = nil
            var bytes = [UInt8](repeating: 0, count: width * height * 4)
            let info = CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue
            bytes.withUnsafeMutableBytes { raw in
                guard let context = CGContext(data: raw.baseAddress, width: width, height: height,
                    bitsPerComponent: 8, bytesPerRow: width * 4, space: CGColorSpaceCreateDeviceRGB(),
                    bitmapInfo: info) else { return }
                context.interpolationQuality = .high
                context.translateBy(x: 0, y: CGFloat(height))
                context.scaleBy(x: 1, y: -1)
                // Desktop BG Opacity fades the picture:80 means20% picture.
                context.setAlpha(CGFloat(1 - Double(min(max(settings.backgroundOpacityPercent, 0), 100)) / 100))
                let factor = max(CGFloat(width) / CGFloat(image.width), CGFloat(height) / CGFloat(image.height))
                let drawn = CGSize(width: CGFloat(image.width) * factor, height: CGFloat(image.height) * factor)
                context.draw(image, in: CGRect(x: (CGFloat(width) - drawn.width) / 2,
                    y: (CGFloat(height) - drawn.height) / 2, width: drawn.width, height: drawn.height))
            }
            let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .bgra8Unorm,
                width: width, height: height, mipmapped: false)
            descriptor.usage = .shaderRead
            if let texture = device.makeTexture(descriptor: descriptor) {
                bytes.withUnsafeBytes { raw in
                    if let address = raw.baseAddress {
                        texture.replace(region: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0,
                                        withBytes: address, bytesPerRow: width * 4)
                    }
                }
                backgroundTexture = texture
            }
        }
        guard let texture = backgroundTexture else { return }
        var uniforms = RectUniforms(rect: Self.vector(rect), viewport: viewport)
        encoder.setRenderPipelineState(labelPipeline)
        encoder.setVertexBytes(&uniforms, length: MemoryLayout<RectUniforms>.stride, index: 0)
        encoder.setFragmentTexture(texture, index: 0)
        encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
    }

    // MARK: The waterfall

    private func syncWaterfall(_ history: WaterfallHistory, referenceHz: Double) {
        guard history.columns > 0 else {
            waterfallTexture = nil
            coverageTexture = nil
            waterfallGeneration = nil
            return
        }
        var uploadAll = false
        if waterfallGeneration != history.layoutGeneration || waterfallTexture?.width != history.columns
            || waterfallTexture?.height != history.capacity {
            let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .r8Unorm, width: history.columns,
                                                                      height: history.capacity, mipmapped: false)
            descriptor.usage = .shaderRead
            waterfallTexture = device.makeTexture(descriptor: descriptor)
            let coverages = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rg32Float, width: 1,
                                                                     height: history.capacity, mipmapped: false)
            coverages.usage = .shaderRead
            coverageTexture = device.makeTexture(descriptor: coverages)
            waterfallReferenceHz = referenceHz.isFinite ? referenceHz : 0
            waterfallGeneration = history.layoutGeneration
            uploadAll = true
        }
        guard let texture = waterfallTexture else {
            return
        }
        if uploadAll {
            // A texture made this frame: no frame in flight reads it.
            Self.uploadWhole(history, referenceHz: waterfallReferenceHz, to: texture, coverage: coverageTexture)
            uploadedLines = history.linesAppended
            return
        }
        let fresh = min(history.linesAppended &- uploadedLines, UInt64(history.capacity))
        for age in 0..<Int(min(fresh, UInt64(history.count))) {
            let row = history.storageRow(age: age)
            let span = Self.coverageSpan(history.coverage(storageRow: row), referenceHz: waterfallReferenceHz)
            // A row a frame still in flight may be drawing: the copy goes
            // through this frame's command buffer, after those frames.
            history.storageLine(row).withUnsafeBytes { raw in
                rowUploads.add(raw, to: texture, row: row, width: history.columns, device: device)
            }
            if let coverageTexture {
                withUnsafeBytes(of: span) { raw in
                    rowUploads.add(raw, to: coverageTexture, row: row, width: 1, device: device)
                }
            }
        }
        uploadedLines = history.linesAppended
    }

    /// A waterfall row's coverage as the shader reads it: its low edge from
    /// `referenceHz` and its span, 0 and 0 where it is not known.
    static func coverageSpan(_ coverage: BandCoverage?, referenceHz: Double) -> SIMD2<Float> {
        guard let coverage, coverage.spanHz > 0 else {
            return SIMD2(0, 0)
        }
        return SIMD2(Float(coverage.lowHz - referenceHz), Float(coverage.spanHz))
    }

    /// Fills a waterfall texture made for `history` (its columns wide, its
    /// capacity tall) with one copy of the whole storage, whose rows are the
    /// texture's rows, and its coverage texture with one copy of every row's
    /// coverage. Turning the phone re-uploads the whole history, and a copy
    /// a row at a time took 16,384 copies into the textures.
    ///
    /// A history with no lines uploads nothing. Rows that hold no line yet
    /// are zero in storage and have no coverage, so they upload zeros.
    static func uploadWhole(_ history: WaterfallHistory, referenceHz: Double, to texture: any MTLTexture,
                            coverage coverageTexture: (any MTLTexture)?) {
        let columns = history.columns
        let rows = history.capacity
        guard history.count > 0, columns > 0, texture.width == columns, texture.height == rows else {
            return
        }
        history.withStorageBytes { raw in
            if raw.count == columns * rows, let base = raw.baseAddress {
                texture.replace(region: MTLRegionMake2D(0, 0, columns, rows), mipmapLevel: 0,
                                withBytes: base, bytesPerRow: columns)
            }
        }
        guard let coverageTexture, coverageTexture.height == rows else {
            return
        }
        var spans = [SIMD2<Float>](repeating: SIMD2(0, 0), count: rows)
        for age in 0..<history.count {
            let row = history.storageRow(age: age)
            spans[row] = coverageSpan(history.coverage(storageRow: row), referenceHz: referenceHz)
        }
        spans.withUnsafeBytes { raw in
            if let base = raw.baseAddress {
                coverageTexture.replace(region: MTLRegionMake2D(0, 0, 1, rows), mipmapLevel: 0, withBytes: base,
                                        bytesPerRow: MemoryLayout<SIMD2<Float>>.stride)
            }
        }
    }

    /// This phone's own gradient as the waterfall's palette.
    private func syncPalette(custom stops: [PaletteStop], low: String?) {
        if customDrawn == stops, paletteTexture != nil, lowColourDrawn == low {
            return
        }
        uploadPalette(BandPalette.table(BandPalette.table(custom: stops), lowColour: low))
        customDrawn = stops
        paletteDrawn = nil
        lowColourDrawn = low
    }

    private func syncPalette(_ palette: StationCatalog.Palette?, low: String?) {
        if let drawn = paletteDrawn, drawn == palette, paletteTexture != nil, customDrawn == nil,
           lowColourDrawn == low {
            return
        }
        uploadPalette(BandPalette.table(BandPalette.table(for: palette), lowColour: low))
        paletteDrawn = .some(palette)
        customDrawn = nil
        lowColourDrawn = low
    }

    private func uploadPalette(_ table: [UInt8]) {
        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba8Unorm, width: BandPalette.entries,
                                                                  height: 1, mipmapped: false)
        descriptor.usage = .shaderRead
        guard let texture = device.makeTexture(descriptor: descriptor) else {
            return
        }
        table.withUnsafeBytes { raw in
            if let base = raw.baseAddress {
                texture.replace(region: MTLRegionMake2D(0, 0, BandPalette.entries, 1), mipmapLevel: 0, withBytes: base,
                                bytesPerRow: BandPalette.entries * 4)
            }
        }
        paletteTexture = texture
    }

    /// Draws the waterfall `lookBack` lines back from the newest (0, live).
    private func drawWaterfall(_ history: WaterfallHistory, rect: CGRect, view: BandCoverage, lookBack: Int = 0,
                               axis: WaterfallTimeAxis?, periodMs: Int, scale: Double, encoder: any MTLRenderCommandEncoder, viewport: SIMD2<Float>) {
        guard rect.width > 0, rect.height > 0, let lines = waterfallTexture ?? paletteTexture,
              let palette = paletteTexture, let coverages = coverageTexture ?? paletteTexture else {
            return
        }
        let height = max(1, Int(ceil(rect.height)))
        let effectiveAxis = history.hasPresentationTimeline ? (axis ?? history.presentationTime(age: lookBack).map { WaterfallTimeAxis(topTime: $0, periodMs: periodMs) }) : nil
        if let effectiveAxis {
            effectiveAxis.fillAges(history: history, heightPixels: height, scale: scale, into: &waterfallMapRows)
        } else {
            if waterfallMapRows.count != height { waterfallMapRows = Array(repeating: WaterfallTimeAxis.blank, count: height) }
            for y in waterfallMapRows.indices { waterfallMapRows[y] = UInt32(y + max(0, lookBack)) }
        }
        let bytes = height * MemoryLayout<UInt32>.stride
        if (waterfallMapBuffers[ring]?.length ?? 0) < bytes {
            waterfallMapBuffers[ring] = device.makeBuffer(length: bytes, options: .storageModeShared)
        }
        guard let map = waterfallMapBuffers[ring] else { return }
        waterfallMapRows.withUnsafeBytes { raw in
            if let base = raw.baseAddress { map.contents().copyMemory(from: base, byteCount: raw.count) }
        }
        var rectUniforms = RectUniforms(rect: Self.vector(rect), viewport: viewport)
        let hasLines = waterfallTexture != nil
        var uniforms = WaterfallUniforms(rect: Self.vector(rect), columns: UInt32(hasLines ? history.columns : 0),
                                         capacity: UInt32(history.capacity), count: UInt32(hasLines ? history.count : 0),
                                         nextRow: UInt32(history.nextStorageRow), background: Self.background,
                                         view: SIMD4(Float(view.lowHz - waterfallReferenceHz), Float(view.spanHz),
                                                     Float(max(0, min(lookBack, history.count))),
                                                     hasLines && coverageTexture != nil ? 1 : 0))
        encoder.setRenderPipelineState(waterfallPipeline)
        encoder.setVertexBytes(&rectUniforms, length: MemoryLayout<RectUniforms>.stride, index: 0)
        encoder.setFragmentBytes(&uniforms, length: MemoryLayout<WaterfallUniforms>.stride, index: 0)
        encoder.setFragmentBuffer(map, offset: 0, index: 1)
        encoder.setFragmentTexture(lines, index: 0)
        encoder.setFragmentTexture(palette, index: 1)
        encoder.setFragmentTexture(coverages, index: 2)
        encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
    }

    // MARK: The 3D view

    /// The 3D scale's backing and ticks: the scale's column darkened so the
    /// surface does not show through its labels, a line down its left edge,
    /// and a short tick at each level the labels name.
    private func addStackScale(layout: BandLayout, geometry: StackedTraceGeometry, step: Double, scale: CGFloat,
                               to vertices: inout [ColourVertex]) {
        let rect = layout.dbmScale
        guard rect.width > 0, rect.height > 0 else {
            return
        }
        Self.addRect(rect, Self.stackScaleBackground, to: &vertices)
        let line = max(1, scale.rounded(.down))
        Self.addRect(CGRect(x: rect.minX, y: rect.minY, width: line, height: rect.height), Self.stackScaleEdge,
                     to: &vertices)
        let arrows = layout.dbmArrows.maxY
        for tick in geometry.scaleTicks(stepDb: step) {
            let y = CGFloat(tick.y).rounded(.down)
            guard y > arrows, y < rect.maxY else {
                continue
            }
            Self.addRect(CGRect(x: rect.minX, y: y, width: 4 * scale, height: line), Self.stackScaleTick,
                         to: &vertices)
        }
    }

    /// Uploads the rows the renderer has not seen, all of them in one copy
    /// after the stack started over.
    private func syncStack(_ stack: StackedTraceHistory, referenceHz: Double) {
        guard stack.columns > 0, stack.count > 0 else {
            return
        }
        var uploadAll = false
        if stackGeneration != stack.layoutGeneration || stackTexture?.width != stack.columns
            || stackTexture?.height != stack.capacity {
            let rows = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rg32Float, width: stack.columns,
                                                                height: stack.capacity, mipmapped: false)
            rows.usage = .shaderRead
            stackTexture = device.makeTexture(descriptor: rows)
            let windows = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba32Float, width: 1,
                                                                   height: stack.capacity, mipmapped: false)
            windows.usage = .shaderRead
            stackWindows = device.makeTexture(descriptor: windows)
            stackReferenceHz = referenceHz.isFinite ? referenceHz : 0
            stackGeneration = stack.layoutGeneration
            uploadAll = true
        }
        guard let texture = stackTexture else {
            return
        }
        if uploadAll {
            // A texture made this frame: no frame in flight reads it.
            Self.uploadWhole(stack, referenceHz: stackReferenceHz, to: texture, windows: stackWindows)
            uploadedRows = stack.rowsAppended
            return
        }
        let fresh = min(stack.rowsAppended &- uploadedRows, UInt64(stack.capacity))
        let rowFloats = stack.columns * 2
        for age in 0..<Int(min(fresh, UInt64(stack.count))) {
            let row = stack.storageRow(age: age)
            let window = Self.stackWindow(stack, age: age, referenceHz: stackReferenceHz)
            // A row a frame still in flight may be drawing: the copy goes
            // through this frame's command buffer, after those frames.
            withUnsafeTemporaryAllocation(of: Float.self, capacity: rowFloats) { packed in
                stack.pack(storageRow: row, into: packed)
                rowUploads.add(UnsafeRawBufferPointer(packed), to: texture, row: row, width: stack.columns, device: device)
            }
            if let stackWindows {
                withUnsafeBytes(of: window) { raw in
                    rowUploads.add(raw, to: stackWindows, row: row, width: 1, device: device)
                }
            }
        }
        uploadedRows = stack.rowsAppended
    }

    /// The window texel of the row `age` rows old: its low edge from
    /// `referenceHz` and its span, its quiet level and whether it has one.
    static func stackWindow(_ stack: StackedTraceHistory, age: Int, referenceHz: Double) -> SIMD4<Float> {
        guard let coverage = stack.window(age: age), coverage.spanHz > 0 else {
            return SIMD4(0, 0, 0, 0)
        }
        let quiet = stack.quiet(age: age)
        return SIMD4(Float(coverage.lowHz - referenceHz), Float(coverage.spanHz), quiet ?? 0, quiet == nil ? 0 : 1)
    }

    /// Writes every row of `stack` and its windows into textures made this
    /// frame, one copy each: no frame in flight reads them. The rows not
    /// held go in too; the shader never draws them.
    static func uploadWhole(_ stack: StackedTraceHistory, referenceHz: Double, to texture: any MTLTexture,
                            windows windowTexture: (any MTLTexture)?) {
        let columns = stack.columns
        let rows = stack.capacity
        guard stack.count > 0, columns > 0, texture.width == columns, texture.height == rows else {
            return
        }
        stack.packedStorage().withUnsafeBytes { raw in
            if let base = raw.baseAddress {
                texture.replace(region: MTLRegionMake2D(0, 0, columns, rows), mipmapLevel: 0, withBytes: base,
                                bytesPerRow: columns * 2 * MemoryLayout<Float>.stride)
            }
        }
        guard let windowTexture else {
            return
        }
        var windows = [SIMD4<Float>](repeating: SIMD4(0, 0, 0, 0), count: rows)
        for age in 0..<stack.count {
            windows[stack.storageRow(age: age)] = stackWindow(stack, age: age, referenceHz: referenceHz)
        }
        windows.withUnsafeBytes { raw in
            if let base = raw.baseAddress {
                windowTexture.replace(region: MTLRegionMake2D(0, 0, 1, rows), mipmapLevel: 0, withBytes: base,
                                      bytesPerRow: MemoryLayout<SIMD4<Float>>.stride)
            }
        }
    }

    /// Copies the rows staged this frame into their textures, in a blit
    /// pass ahead of the frame's drawing. Metal orders the copy after the
    /// frames already committed that read the textures, so a frame in
    /// flight draws the rows it was made with, never one written over it.
    private func encodeRowUploads(_ commandBuffer: any MTLCommandBuffer) {
        let staging = rowUploads.buffer
        stagingBuffers[ring] = staging
        // A buffer far bigger than its frames need (after a burst) goes once
        // it has stayed so for a while; the next frame makes one its size.
        // This frame's copy keeps its own hold on it.
        if let staging, staging.length > max(RowUploads.smallestBuffer, 4 * rowUploads.used) {
            stagingOversized[ring] += 1
            if stagingOversized[ring] >= RowUploads.oversizedFramesKept {
                stagingBuffers[ring] = nil
                stagingOversized[ring] = 0
            }
        } else {
            stagingOversized[ring] = 0
        }
        guard let staging, !rowUploads.copies.isEmpty, let blit = commandBuffer.makeBlitCommandEncoder() else {
            return
        }
        for copy in rowUploads.copies {
            blit.copy(from: staging, sourceOffset: copy.offset, sourceBytesPerRow: copy.bytesPerRow,
                      sourceBytesPerImage: copy.bytesPerRow, sourceSize: MTLSize(width: copy.width, height: 1, depth: 1),
                      to: copy.texture, destinationSlice: 0, destinationLevel: 0,
                      destinationOrigin: MTLOrigin(x: 0, y: copy.row, z: 0))
        }
        blit.endEncoding()
    }

    /// The stacked trace over the spectrum's plot, oldest row first, each
    /// row a curtain to the floor, the newest growing in at the front as
    /// the glide runs.
    private func drawStack(_ stack: StackedTraceHistory, overlay: StackedTraceOverlay, geometry: StackedTraceGeometry,
                           settings: BandDisplaySettings, markers: [SliceMarkers.Marker], view: BandCoverage,
                           scale: CGFloat, target: CGSize, encoder: any MTLRenderCommandEncoder,
                           viewport: SIMD2<Float>) {
        guard stack.count > 0, stack.columns > 0, let rows = stackTexture, let windows = stackWindows,
              let palette = paletteTexture, view.spanHz > 0, geometry.size.width > 0, geometry.size.height > 0 else {
            return
        }
        var uniforms = StackedUniforms()
        uniforms.plot = SIMD4(0, 0, Float(geometry.size.width), Float(geometry.size.height))
        uniforms.background = Self.background
        uniforms.shape = SIMD4(Float(geometry.shape.backWidth), Float(geometry.shape.depthSpan),
                               Float(geometry.shape.ridge), Float(StackedTrace.heightCurve))
        uniforms.levels = SIMD4(Float(geometry.floorDbm), Float(geometry.heightRangeDb),
                                Float(geometry.colourRangeDb), Float(geometry.gamma))
        let rowSpan = StackedTrace.rowSpan(spanPercent: settings.threeDSpan, shape: geometry.shape,
                                           availableFactor: overlay.availableSpanFactor)
        uniforms.look = SIMD4(Float(StackedTrace.haze), Float(StackedTrace.curtainFootColour),
                              Float(StackedTrace.lineHalfWidthPixels), Float(rowSpan))
        uniforms.view = SIMD4(Float(view.lowHz - stackReferenceHz), Float(view.spanHz), 0,
                              Float(StackedTrace.visibleRows))
        // The glide's depths and opacities, and the lines' and the ends'
        // constants, from StackedTraceGeometry and StackedTrace: the
        // numbers the tests check are the ones the shader draws with.
        let glide = min(max(overlay.glide, 0), 1)
        uniforms.glides = SIMD4(Float(glide), Float(StackedTraceGeometry.frontOpacity(glide: glide)),
                                Float(StackedTraceGeometry.backOpacity(glide: glide)),
                                Float(StackedTraceGeometry.backDepth))
        uniforms.line = SIMD4(Float(StackedTrace.lineGrey), Float(StackedTrace.lineGreyFarShare),
                              Float(StackedTrace.lineFarStrength), Float(StackedTrace.lineNearExtra))
        uniforms.lineFloor = SIMD4(Float(StackedTrace.lineOverFloorShare), Float(StackedTrace.lineFloorSpan),
                                   Float(StackedTrace.sideFadePixels), Float(StackedTrace.lineEdgeSoftening))
        var shadows = Array(repeating: SIMD4<Float>(0, 0, 0, 0), count: StackedUniforms.shadowSlots)
        var cues = shadows
        var passbands = 0
        if settings.showRxPassband, settings.threeDSliceShadow {
            for marker in markers where !marker.foreign && passbands < StackedUniforms.shadowSlots {
                let low = (marker.passbandHz.lowerBound - view.lowHz) / view.spanHz
                let high = (marker.passbandHz.upperBound - view.lowHz) / view.spanHz
                guard high >= 0, low <= 1 else {
                    continue
                }
                shadows[passbands] = SIMD4(Float(low), Float(high), Float((marker.centerHz - view.lowHz) / view.spanHz), 0)
                cues[passbands] = marker.style.triangle
                passbands += 1
            }
        }
        uniforms.setShadows(shadows, cues: cues)
        uniforms.shadowMeta = SIMD4(Float(passbands), Float(StackedTrace.shadowStrength),
                                    Float(StackedTrace.shadowCueStrength), Float(0.75 * scale))
        uniforms.viewport = viewport
        uniforms.columns = UInt32(stack.columns)
        uniforms.capacity = UInt32(stack.capacity)
        uniforms.count = UInt32(stack.count)
        uniforms.newestRow = UInt32(stack.storageRow(age: 0))
        let mesh = StackedTrace.meshColumns(columns: stack.columns, rowSpan: rowSpan)
        uniforms.meshColumns = UInt32(mesh)
        // Only the plot: the surface never reaches the strip or the waterfall.
        let width = min(Int(geometry.size.width), Int(target.width))
        let height = min(Int(geometry.size.height), Int(target.height))
        guard width > 0, height > 0 else {
            return
        }
        encoder.setScissorRect(MTLScissorRect(x: 0, y: 0, width: width, height: height))
        encoder.setRenderPipelineState(stackedPipeline)
        encoder.setVertexBytes(&uniforms, length: MemoryLayout<StackedUniforms>.stride, index: 0)
        encoder.setFragmentBytes(&uniforms, length: MemoryLayout<StackedUniforms>.stride, index: 0)
        encoder.setVertexTexture(rows, index: 0)
        encoder.setVertexTexture(windows, index: 1)
        encoder.setFragmentTexture(palette, index: 0)
        // The back's two layers, the rows that glide between, the front's
        // two layers; the shader leaves out the rows the stack does not hold.
        encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: mesh * 2,
                               instanceCount: StackedTrace.visibleRows + 2)
        // The ridge lines over the whole stack, one at each row's depth from
        // the front back, each in two layers.
        let lineDepths = min(stack.count, stack.capacity, StackedTrace.visibleRows)
        encoder.setRenderPipelineState(stackedLinePipeline)
        encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: mesh * 2,
                               instanceCount: lineDepths * 2)
        encoder.setScissorRect(MTLScissorRect(x: 0, y: 0, width: Int(target.width), height: Int(target.height)))
    }

    // MARK: Geometry to triangles

    private func drawColour(_ vertices: [ColourVertex], slot: Int, encoder: any MTLRenderCommandEncoder,
                            viewport: inout SIMD2<Float>) {
        drawColour(fillVertices(vertices, slot: slot), range: 0..<vertices.count, encoder: encoder,
                   viewport: &viewport)
    }

    /// This frame's `vertices` in the ring's buffer `slot`, nil when there
    /// are none.
    private func fillVertices(_ vertices: [ColourVertex], slot: Int) -> (any MTLBuffer)? {
        guard !vertices.isEmpty else {
            return nil
        }
        let length = vertices.count * MemoryLayout<ColourVertex>.stride
        if (vertexBuffers[slot]?.length ?? 0) < length {
            // Grown with room to spare, so a busier frame does not reallocate.
            vertexBuffers[slot] = device.makeBuffer(length: length * 3 / 2, options: .storageModeShared)
        }
        guard let buffer = vertexBuffers[slot] else {
            return nil
        }
        vertices.withUnsafeBytes { raw in
            if let base = raw.baseAddress {
                buffer.contents().copyMemory(from: base, byteCount: raw.count)
            }
        }
        return buffer
    }

    /// Draws the vertices `range` of `buffer`.
    private func drawColour(_ buffer: (any MTLBuffer)?, range: Range<Int>, encoder: any MTLRenderCommandEncoder,
                            viewport: inout SIMD2<Float>) {
        guard let buffer, !range.isEmpty else {
            return
        }
        encoder.setRenderPipelineState(colourPipeline)
        encoder.setVertexBuffer(buffer, offset: 0, index: 0)
        encoder.setVertexBytes(&viewport, length: MemoryLayout<SIMD2<Float>>.stride, index: 1)
        encoder.drawPrimitives(type: .triangle, vertexStart: range.lowerBound, vertexCount: range.count)
    }

    private static func addRect(_ rect: CGRect, _ colour: SIMD4<Float>, to vertices: inout [ColourVertex]) {
        guard rect.width > 0, rect.height > 0 else {
            return
        }
        let a = SIMD2<Float>(Float(rect.minX), Float(rect.minY))
        let b = SIMD2<Float>(Float(rect.maxX), Float(rect.minY))
        let c = SIMD2<Float>(Float(rect.maxX), Float(rect.maxY))
        let d = SIMD2<Float>(Float(rect.minX), Float(rect.maxY))
        // One by one, so no list is made for each rectangle.
        vertices.append(ColourVertex(position: a, colour: colour))
        vertices.append(ColourVertex(position: b, colour: colour))
        vertices.append(ColourVertex(position: c, colour: colour))
        vertices.append(ColourVertex(position: a, colour: colour))
        vertices.append(ColourVertex(position: c, colour: colour))
        vertices.append(ColourVertex(position: d, colour: colour))
    }

    static func addPolyline(_ points: [SIMD2<Float>], width: Float, colour: SIMD4<Float>,
                                    to vertices: inout [ColourVertex]) {
        guard points.count > 1 else {
            return
        }
        let half = width / 2
        for index in 0..<(points.count - 1) {
            addSegment(points[index], points[index + 1], half: half, colour: colour, to: &vertices)
        }
    }

    /// One straight piece of a line `2 * half` wide, from `a` to `b`.
    private static func addSegment(_ a: SIMD2<Float>, _ b: SIMD2<Float>, half: Float, colour: SIMD4<Float>,
                                   to vertices: inout [ColourVertex]) {
        let along = b - a
        let length = (along * along).sum().squareRoot()
        guard length > 0 else {
            return
        }
        let normal = SIMD2<Float>(-along.y, along.x) / length * half
        let a0 = a + normal
        let a1 = a - normal
        let b0 = b + normal
        let b1 = b - normal
        vertices.append(ColourVertex(position: a0, colour: colour))
        vertices.append(ColourVertex(position: b0, colour: colour))
        vertices.append(ColourVertex(position: b1, colour: colour))
        vertices.append(ColourVertex(position: a0, colour: colour))
        vertices.append(ColourVertex(position: b1, colour: colour))
        vertices.append(ColourVertex(position: a1, colour: colour))
    }

    /// A filled circle, as a fan of thin triangles.
    static func addDisc(_ centre: SIMD2<Float>, radius: Float, colour: SIMD4<Float>,
                        to vertices: inout [ColourVertex]) {
        let steps = 24
        for step in 0..<steps {
            let a = Float(step) / Float(steps) * 2 * .pi
            let b = Float(step + 1) / Float(steps) * 2 * .pi
            vertices.append(ColourVertex(position: centre, colour: colour))
            vertices.append(ColourVertex(position: centre + SIMD2(cos(a), sin(a)) * radius, colour: colour))
            vertices.append(ColourVertex(position: centre + SIMD2(cos(b), sin(b)) * radius, colour: colour))
        }
    }

    /// Where the split's handle sits in the frequency-scale row, in pixels.
    static func splitHandleRect(layout: BandLayout, scale: CGFloat) -> CGRect {
        let row = layout.frequencyScale
        let width = (splitHandleSize.width * scale).rounded()
        let height = min((splitHandleSize.height * scale).rounded(), row.height)
        return CGRect(x: row.minX + (splitHandleInsetPoints * scale).rounded(),
                      y: (row.midY - height / 2).rounded(), width: width, height: height)
    }

    /// The split's handle: three bars across, top, middle and foot.
    static func addSplitHandle(layout: BandLayout, scale: CGFloat, to vertices: inout [ColourVertex]) {
        guard layout.frequencyScale.height > 0 else {
            return
        }
        let rect = splitHandleRect(layout: layout, scale: scale)
        let bar = max(1, (splitHandleBarPoints * scale).rounded())
        for y in [rect.minY, (rect.midY - bar / 2).rounded(), rect.maxY - bar] {
            addRect(CGRect(x: rect.minX, y: y, width: rect.width, height: bar), splitHandleColour, to: &vertices)
        }
    }

    /// A ring `stroke` wide about `radius`, as a band of thin quads.
    static func addRing(_ centre: SIMD2<Float>, radius: Float, stroke: Float, colour: SIMD4<Float>,
                        to vertices: inout [ColourVertex]) {
        let steps = 24
        let inner = max(0, radius - stroke / 2)
        let outer = radius + stroke / 2
        for step in 0..<steps {
            let a = Float(step) / Float(steps) * 2 * .pi
            let b = Float(step + 1) / Float(steps) * 2 * .pi
            let da = SIMD2(cos(a), sin(a))
            let db = SIMD2(cos(b), sin(b))
            let corners = [centre + da * inner, centre + da * outer, centre + db * outer,
                           centre + da * inner, centre + db * outer, centre + db * inner]
            for corner in corners {
                vertices.append(ColourVertex(position: corner, colour: colour))
            }
        }
    }

    /// `points` (left to right, as a trace's are) as a line `width` wide,
    /// drawn in dashes `dash` across with `gap` across left out between
    /// them. Measured across, not along the line, so a trace's steep rises
    /// stay whole and the dashes cost no more than the line itself.
    static func addDashedPolyline(_ points: [SIMD2<Float>], width: Float, dash: Float, gap: Float,
                                  colour: SIMD4<Float>, to vertices: inout [ColourVertex]) {
        guard points.count > 1, dash > 0 else {
            return
        }
        let period = dash + max(gap, 0)
        let half = width / 2
        for index in 0..<(points.count - 1) {
            let a = points[index]
            let b = points[index + 1]
            let across = b.x - a.x
            guard across > 0 else {
                // A step straight up or down: whole when it falls in a dash.
                if a.x - (a.x / period).rounded(.down) * period < dash {
                    addSegment(a, b, half: half, colour: colour, to: &vertices)
                }
                continue
            }
            var x = a.x
            while x < b.x {
                let start = (x / period).rounded(.down) * period
                let dashEnd = start + dash
                let next = min(b.x, x < dashEnd ? dashEnd : start + period)
                if x < dashEnd {
                    let from = x == a.x ? a : a + (b - a) * ((x - a.x) / across)
                    let to = next == b.x ? b : a + (b - a) * ((next - a.x) / across)
                    addSegment(from, to, half: half, colour: colour, to: &vertices)
                }
                x = next > x ? next : b.x
            }
        }
    }

    /// A row `height` high at `y`, from `left` to `right` in dashes `dash`
    /// long with `gap` left out between them.
    private static func addDashesAcross(y: Double, height: Double, from left: Double, to right: Double, dash: Double,
                                        gap: Double, colour: SIMD4<Float>, to vertices: inout [ColourVertex]) {
        guard dash > 0, right > left else {
            return
        }
        var x = left
        while x < right {
            addRect(CGRect(x: x, y: y, width: min(dash, right - x), height: height), colour, to: &vertices)
            x += dash + max(gap, 0)
        }
    }

    private static func clampY(_ y: Double, _ geometry: BandGeometry) -> Double {
        min(max(y, 0), Double(geometry.size.height))
    }

    private static func vector(_ rect: CGRect) -> SIMD4<Float> {
        SIMD4(Float(rect.minX), Float(rect.minY), Float(rect.width), Float(rect.height))
    }
}

/// The 3D view's shader uniforms, laid out as `StackedUniforms` in
/// `Band.metal`: two four-float rows, two arrays of eight, eight more rows,
/// then the viewport and five counts.
struct StackedUniforms {
    typealias Eight = (SIMD4<Float>, SIMD4<Float>, SIMD4<Float>, SIMD4<Float>,
                       SIMD4<Float>, SIMD4<Float>, SIMD4<Float>, SIMD4<Float>)
    static let shadowSlots = 8
    private static let none = SIMD4<Float>(0, 0, 0, 0)

    var plot = SIMD4<Float>(0, 0, 0, 0)
    var background = SIMD4<Float>(0, 0, 0, 1)
    var shadows: Eight = (none, none, none, none, none, none, none, none)
    var cues: Eight = (none, none, none, none, none, none, none, none)
    var shape = SIMD4<Float>(0, 0, 0, 0)
    var levels = SIMD4<Float>(0, 0, 0, 0)
    var look = SIMD4<Float>(0, 0, 0, 0)
    var view = SIMD4<Float>(0, 0, 0, 0)
    var shadowMeta = SIMD4<Float>(0, 0, 0, 0)
    var glides = SIMD4<Float>(0, 0, 0, 0)
    var line = SIMD4<Float>(0, 0, 0, 0)
    var lineFloor = SIMD4<Float>(0, 0, 0, 0)
    var viewport = SIMD2<Float>(0, 0)
    var columns: UInt32 = 0
    var capacity: UInt32 = 0
    var count: UInt32 = 0
    var newestRow: UInt32 = 0
    var meshColumns: UInt32 = 0

    mutating func setShadows(_ bands: [SIMD4<Float>], cues colours: [SIMD4<Float>]) {
        func eight(_ list: [SIMD4<Float>]) -> Eight {
            let at = { (index: Int) in index < list.count ? list[index] : Self.none }
            return (at(0), at(1), at(2), at(3), at(4), at(5), at(6), at(7))
        }
        shadows = eight(bands)
        cues = eight(colours)
    }
}

/// A frame's encoding time, set once encoding ends and read when the
/// graphics finish it (always after).
final class CPUSeconds: @unchecked Sendable {
    private let lock = NSLock()
    private var seconds = 0.0

    var value: Double {
        get { lock.withLock { seconds } }
        set { lock.withLock { seconds = newValue } }
    }
}

/// One frame's new rows, written straight into the frame's staging buffer
/// and listed for the frame's blit pass to copy into their textures.
struct RowUploads {
    struct Copy {
        var texture: any MTLTexture
        var row: Int
        var width: Int
        var offset: Int
        var bytesPerRow: Int
    }

    /// Each copy's bytes start on this boundary, as a copy from a buffer asks.
    static let alignment = 16
    /// The size a staging buffer is made at least, and may stay at for good.
    static let smallestBuffer = 64 * 1024
    /// Frames a staging buffer may stay bigger than it needs before it goes.
    static let oversizedFramesKept = 120
    /// This frame's staging buffer: the slot's own, or a bigger one made
    /// when this frame's rows outgrew it.
    private(set) var buffer: (any MTLBuffer)?
    /// The bytes this frame has written into it.
    private(set) var used = 0
    private(set) var copies: [Copy] = []

    /// Starts a frame on its slot's staging buffer, nil when it has none.
    mutating func begin(with buffer: (any MTLBuffer)?) {
        self.buffer = buffer
        used = 0
        copies.removeAll(keepingCapacity: true)
    }

    /// Stages `bytes`, one texture row `width` texels wide, for `row` of
    /// `texture`. A buffer too small is replaced by one twice its size (the
    /// slot's buffer is free: its last frame has finished).
    mutating func add(_ bytes: UnsafeRawBufferPointer, to texture: any MTLTexture, row: Int, width: Int,
                      device: any MTLDevice) {
        guard let source = bytes.baseAddress, bytes.count > 0 else {
            return
        }
        let offset = (used + Self.alignment - 1) / Self.alignment * Self.alignment
        let end = offset + bytes.count
        if (buffer?.length ?? 0) < end {
            let length = max(Self.smallestBuffer, end, 2 * (buffer?.length ?? 0))
            guard let grown = device.makeBuffer(length: length, options: .storageModeShared) else {
                return
            }
            if let buffer, used > 0 {
                grown.contents().copyMemory(from: buffer.contents(), byteCount: used)
            }
            buffer = grown
        }
        guard let buffer else {
            return
        }
        (buffer.contents() + offset).copyMemory(from: source, byteCount: bytes.count)
        used = end
        copies.append(Copy(texture: texture, row: row, width: width, offset: offset, bytesPerRow: bytes.count))
    }
}
