import { useCallback, useEffect, useRef, useState } from 'react'

type WasmModule = {
  cwrap: (name: string, returnType: string, argumentTypes: string[]) => (...args: (number | string)[]) => number
  _malloc: (size: number) => number
  _free: (pointer: number) => void
  HEAPU32: Uint32Array
}

type Prepared = {
  context: AudioContext
  buffer: AudioBuffer
  wasm: WasmModule
  render: (...args: (number | string)[]) => number
  output: number
  outputCapacity: number
  canvas: HTMLCanvasElement
  size: RenderSize
  masks: Map<number, Uint8Array>
  image: ImageData
  atlas: HTMLCanvasElement
  quality: number
  renderMs: number
  renderSamples: number
}

type RenderSize = { width: number; height: number; ratio: number; columns: number; rows: number; cellWidth: number; cellHeight: number }

const charset = ' .,:;i1tfLCG08@'
const messageGlyphs = 'For someone very special'
const edgeGlyphs = ['-', '|', '/', '\\']
const fontFamily = 'ui-monospace, SFMono-Regular, Menlo, Consolas, monospace'

function dimensions(canvas: HTMLCanvasElement, quality = 1): RenderSize {
  const bounds = canvas.getBoundingClientRect()
  const ratio = Math.min(window.devicePixelRatio || 1, 2.5)
  const width = Math.max(1, Math.round(bounds.width * ratio))
  const height = Math.max(1, Math.round(bounds.height * ratio))
  // Cell width tracks viewport width, so desktop reaches 220–320 columns while
  // phone layouts stay legible instead of forcing desktop density onto mobile.
  const columns = Math.max(42, Math.min(320, Math.round(bounds.width / 6.1 * quality)))
  const rows = Math.max(24, Math.min(180, Math.round(bounds.height / 11.5 * quality)))
  return { width, height, ratio, columns, rows, cellWidth: Math.ceil(width / columns), cellHeight: Math.ceil(height / rows) }
}

function glyphMasks(prepared: Prepared, size: RenderSize) {
  const glyphs = [...new Set([...charset, ...edgeGlyphs, ...messageGlyphs])]
  const { atlas } = prepared
  const ctx = atlas.getContext('2d', { willReadFrequently: true })
  if (!ctx) throw new Error('Canvas glyph atlas is unavailable')
  atlas.width = size.cellWidth * glyphs.length
  atlas.height = size.cellHeight
  ctx.clearRect(0, 0, atlas.width, atlas.height)
  ctx.fillStyle = '#fff'
  ctx.font = `${Math.max(6, size.cellHeight * 0.9)}px ${fontFamily}`
  ctx.textAlign = 'center'
  ctx.textBaseline = 'middle'
  for (let i = 0; i < glyphs.length; i++) ctx.fillText(glyphs[i], i * size.cellWidth + size.cellWidth / 2, size.cellHeight / 2)
  const pixels = ctx.getImageData(0, 0, atlas.width, atlas.height).data
  const masks = new Map<number, Uint8Array>()
  for (let i = 0; i < glyphs.length; i++) {
    const mask = new Uint8Array(size.cellWidth * size.cellHeight)
    for (let y = 0; y < size.cellHeight; y++) for (let x = 0; x < size.cellWidth; x++) {
      mask[y * size.cellWidth + x] = pixels[(y * atlas.width + i * size.cellWidth + x) * 4 + 3]
    }
    masks.set(glyphs[i].charCodeAt(0), mask)
  }
  prepared.masks = masks
  prepared.image = new ImageData(size.width, size.height)
}

function drawFrame(target: HTMLCanvasElement, prepared: Prepared, size: RenderSize, time: number) {
  const started = performance.now()
  const { wasm } = prepared
  if (target.width !== size.width || target.height !== size.height) {
    target.width = size.width
    target.height = size.height
  }
  if (prepared.size.columns !== size.columns || prepared.size.rows !== size.rows || prepared.size.width !== size.width || prepared.size.height !== size.height) {
    prepared.size = size
    glyphMasks(prepared, size)
    const required = size.columns * size.rows
    if (required > prepared.outputCapacity) {
      wasm._free(prepared.output)
      prepared.output = wasm._malloc(required * 4)
      if (!prepared.output) throw new Error('WASM output allocation failed')
      prepared.outputCapacity = required
    }
  }
  prepared.render(size.columns, size.rows, time, charset, prepared.output)
  const heap = wasm.HEAPU32
  const cells = heap.subarray(prepared.output >>> 2, (prepared.output >>> 2) + size.columns * size.rows)
  const pixels = prepared.image.data
  pixels.fill(0)
  // ImageData replaces pixels instead of alpha blending them. Keep the empty
  // canvas explicitly opaque black, including on alpha:false Safari contexts.
  for (let alpha = 3; alpha < pixels.length; alpha += 4) pixels[alpha] = 255
  for (let row = 0; row < size.rows; row++) for (let col = 0; col < size.columns; col++) {
    const packed = cells[row * size.columns + col]
    const code = packed >>> 24
    if (code === 0 || code === 32) continue
    const mask = prepared.masks.get(code)
    if (!mask) continue
    const red = (packed >>> 16) & 255, green = (packed >>> 8) & 255, blue = packed & 255
    const x0 = col * size.cellWidth, y0 = row * size.cellHeight
    for (let gy = 0; gy < size.cellHeight && y0 + gy < size.height; gy++) {
      const maskOffset = gy * size.cellWidth
      let out = ((y0 + gy) * size.width + x0) * 4
      for (let gx = 0; gx < size.cellWidth && x0 + gx < size.width; gx++, out += 4) {
        const alpha = mask[maskOffset + gx]
        if (alpha < 24) continue
        pixels[out] = red; pixels[out + 1] = green; pixels[out + 2] = blue; pixels[out + 3] = alpha
      }
    }
  }
  const context = target.getContext('2d', { alpha: false })
  if (!context) throw new Error('Canvas 2D is unavailable')
  context.putImageData(prepared.image, 0, 0)
  const elapsed = performance.now() - started
  prepared.renderMs = prepared.renderMs * 0.88 + elapsed * 0.12
  prepared.renderSamples++
  if (import.meta.env.DEV) (window as Window & { __asciiPerf?: object }).__asciiPerf = { ms: Number(prepared.renderMs.toFixed(2)), columns: size.columns, rows: size.rows, samples: prepared.renderSamples }
}

export default function App() {
  const [state, setState] = useState<'loading' | 'ready' | 'playing' | 'failed'>('loading')
  const [attempt, setAttempt] = useState(0)
  const canvasRef = useRef<HTMLCanvasElement>(null)
  const preparedRef = useRef<Prepared | null>(null)
  const beginRef = useRef<() => void>(() => undefined)
  const stateRef = useRef(state)
  stateRef.current = state

  useEffect(() => {
    let active = true
    let frame = 0
    let source: AudioBufferSourceNode | null = null
    let startAt = 0
    let cleanupResize = () => {}
    let animationLoop = () => {}
    const canvas = canvasRef.current
    if (!canvas) return
    preparedRef.current = null
    setState('loading')

    const prepare = async () => {
      let audioContext: AudioContext | null = null
      try {
        const moduleUrl = new URL(`${import.meta.env.BASE_URL}engine/ascii_engine.js`, location.href).href
        const audioUrl = import.meta.env.DEV
          ? '/__local_audio__/weird-fishes.mp3'
          : import.meta.env.VITE_AUDIO_URL
        if (!audioUrl) throw new Error('A licensed production audio URL has not been configured')
        const [loaded, audioResponse] = await Promise.all([
          import(/* @vite-ignore */ moduleUrl),
          fetch(audioUrl, { cache: 'no-store' }),
          document.fonts.ready,
          document.fonts.load(`13px ${fontFamily}`),
        ]).then(([engine, response]) => [engine as unknown, response as Response] as const)
        if (!audioResponse.ok) throw new Error('The configured audio source is unavailable')
        const audioBytes = await audioResponse.arrayBuffer()
        if (!active) return
        const AudioContextClass = window.AudioContext || (window as typeof window & { webkitAudioContext?: typeof AudioContext }).webkitAudioContext
        if (!AudioContextClass) throw new Error('Web Audio is unavailable')
        audioContext = new AudioContextClass()
        const buffer = await audioContext.decodeAudioData(audioBytes.slice(0))
        if (!buffer.length || !buffer.duration || buffer.numberOfChannels < 1) throw new Error('The audio could not be decoded')
        const createModule = (loaded as { default: (options: object) => Promise<WasmModule> }).default
        const wasm = await createModule({})
        if (!active) { await audioContext.close(); return }
        const render = wasm.cwrap('render_showcase_cells', 'number', ['number', 'number', 'number', 'string', 'number'])
        let quality = 1
        const size = dimensions(canvas, quality)
        const outputCapacity = size.columns * size.rows
        const output = wasm._malloc(outputCapacity * 4)
        if (!output) throw new Error('WASM output allocation failed')
        const firstFrame = document.createElement('canvas')
        const prepared: Prepared = { context: audioContext, buffer, wasm, render, output, outputCapacity, canvas: firstFrame, size: { ...size, columns: 0, rows: 0, width: 0, height: 0 }, masks: new Map(), image: new ImageData(1, 1), atlas: document.createElement('canvas'), quality, renderMs: 0, renderSamples: 0 }
        drawFrame(firstFrame, prepared, size, 0)
        // Exercise the opening, every fish morph, particle cloud, plant, bud,
        // bloom, message and outro before exposing the start gesture.
        const warmupTimes = [10, 80, 147, 157, 167, 177, 187, 197, 205, 213, 230, 246, 316]
        const warmColumns = Math.min(size.columns, 120), warmRows = Math.min(size.rows, 70)
        for (const warmTime of warmupTimes) {
          render(warmColumns, warmRows, warmTime, charset, output)
          const frameCells = wasm.HEAPU32.subarray(output >>> 2, (output >>> 2) + warmColumns * warmRows)
          if (!frameCells.some(value => value !== 0)) throw new Error(`Scene geometry failed to initialize at ${warmTime}s`)
        }
        preparedRef.current = prepared
        if (active) setState('ready')

        const animate = () => {
          if (!active || !preparedRef.current || !startAt) return
          const now = audioContext!.currentTime
          if (now >= startAt) {
            if (prepared.renderSamples > 40 && prepared.renderSamples % 30 === 0) {
              if (prepared.renderMs > 15.5 && quality > .68) quality = Math.max(.68, quality - .08)
              else if (prepared.renderMs < 10.5 && quality < 1) quality = Math.min(1, quality + .04)
            }
            prepared.quality = quality
            const currentSize = dimensions(canvas, quality)
            const elapsed = now - startAt
            drawFrame(canvas, prepared, currentSize, elapsed)
          }
          frame = requestAnimationFrame(animate)
        }
        const onResize = () => { /* next audio-clock frame rebuilds the cell atlas and buffer */ }
        window.addEventListener('resize', onResize)
        cleanupResize = () => window.removeEventListener('resize', onResize)
        animationLoop = animate
      } catch (error) {
        console.error('ASCII Studio initialization failed', error)
        if (audioContext && audioContext.state !== 'closed') await audioContext.close().catch(() => undefined)
        if (active) setState('failed')
      }
    }
    void prepare()

    const begin = async () => {
      const prepared = preparedRef.current
      if (!prepared || !active || stateRef.current !== 'ready') return
      try {
        await prepared.context.resume()
        if (!active || prepared.context.state !== 'running') throw new Error('Audio playback was not unlocked')
        const size = dimensions(canvas, prepared.quality)
        drawFrame(prepared.canvas, prepared, size, 0)
        const visibleContext = canvas.getContext('2d', { alpha: false })
        if (!visibleContext) throw new Error('Canvas 2D is unavailable')
        canvas.width = size.width; canvas.height = size.height
        visibleContext.drawImage(prepared.canvas, 0, 0)
        // Always begin at the start of the track. Development preview offsets
        // made a normal refresh appear to skip straight to the fish scene.
        const offset = 0
        startAt = prepared.context.currentTime + 0.12
        source = prepared.context.createBufferSource()
        source.buffer = prepared.buffer
        source.connect(prepared.context.destination)
        source.start(startAt, offset)
        setState('playing')
        const playbackOrigin = startAt - offset
        // All scene changes are keyed to the decoded audio's own playback clock.
        const syncedLoop = () => {
          if (!active || !preparedRef.current) return
          const now = prepared.context.currentTime
          if (now >= startAt) {
            if (prepared.renderSamples > 40 && prepared.renderSamples % 30 === 0) {
              if (prepared.renderMs > 15.5 && prepared.quality > .68) prepared.quality = Math.max(.68, prepared.quality - .08)
              else if (prepared.renderMs < 10.5 && prepared.quality < 1) prepared.quality = Math.min(1, prepared.quality + .04)
            }
            drawFrame(canvas, prepared, dimensions(canvas, prepared.quality), Math.max(0, now - playbackOrigin))
          }
          frame = requestAnimationFrame(syncedLoop)
        }
        animationLoop = syncedLoop
        animationLoop()
      } catch (error) {
        console.error('ASCII Studio playback failed', error)
        setState('failed')
      }
    }
    beginRef.current = () => { void begin() }
    return () => {
      active = false
      cancelAnimationFrame(frame)
      cleanupResize()
      source?.stop()
      const prepared = preparedRef.current
      preparedRef.current = null
      if (prepared?.output) prepared.wasm._free(prepared.output)
      const context = prepared?.context
      if (context && context.state !== 'closed') void context.close()
    }
  }, [attempt])

  const retry = useCallback(() => { preparedRef.current = null; setAttempt(value => value + 1) }, [])

  return (
    <main className={`screen ${state}`}>
      <canvas ref={canvasRef} aria-label="Animated ASCII butterfly and betta fish" />
      {state === 'ready' && <button className="start" onClick={() => beginRef.current()}>Touch to begin</button>}
      {state === 'failed' && <button className="start retry" onClick={retry}>Retry</button>}
    </main>
  )
}
