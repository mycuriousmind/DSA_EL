import { useCallback, useEffect, useRef, useState, type ReactNode } from 'react'
import { ChevronLeft, ChevronRight, Pause, Play, RotateCcw, TriangleAlert } from 'lucide-react'

export interface TraceStep<T> {
  t: number
  event: string
  description: string
  state: T
}

interface Result<T, S, M> {
  result: T
  steps: TraceStep<S>[]
  metrics: M
}

export function useExperiment<R, S, M = Record<string, never>>() {
  const pending = useRef<AbortController | null>(null)
  const [data, setData] = useState<Result<R, S, M> | null>(null)
  const [error, setError] = useState('')
  const [busy, setBusy] = useState(false)
  const [index, setIndex] = useState(0)
  const [playing, setPlaying] = useState(false)
  const [speed, setSpeed] = useState(1)
  const last = Math.max(0, (data?.steps.length ?? 1) - 1)
  useEffect(() => () => pending.current?.abort(), [])
  useEffect(() => {
    if (!playing || index >= last) return
    const timer = window.setTimeout(() => {
      setIndex(index + 1)
      if (index + 1 === last) setPlaying(false)
    }, 420 / speed)
    return () => window.clearTimeout(timer)
  }, [playing, index, last, speed])

  const run = useCallback(async (path: string, input: object, config: object = {}) => {
    pending.current?.abort()
    const controller = new AbortController()
    pending.current = controller
    setBusy(true)
    setError('')
    setPlaying(false)
    setData(null)
    try {
      const response = await fetch('/api/' + path, {
        method: 'POST', body: JSON.stringify({ input, config }),
        headers: { 'Content-Type': 'application/json' }, signal: controller.signal,
      })
      const body = await response.json().catch(() => null)
      if (!response.ok || !body?.ok) {
        throw new Error(body?.error?.message ?? 'The API did not respond. Check that the local backend is running.')
      }
      if (!controller.signal.aborted) {
        setIndex(0)
        setData(body)
      }
    } catch (cause) {
      if (!controller.signal.aborted) setError(cause instanceof Error ? cause.message : 'Simulation failed.')
    } finally {
      if (!controller.signal.aborted) setBusy(false)
    }
  }, [])

  function seek(next: number) {
    setPlaying(false)
    setIndex(Math.max(0, Math.min(last, next)))
  }
  const count = data?.steps.length ?? 0
  return {
    run, busy, error, setError, data, index, step: data?.steps[index],
    replay: {
      index, last, count, playing, speed, seek, setSpeed,
      toggle: () => {
        if (!playing && index === last) setIndex(0)
        setPlaying(!playing)
      },
    },
  }
}

export function ReplayBar({ replay }: { replay: ReturnType<typeof useExperiment>['replay'] }) {
  const { index, last, count, playing, speed, seek, setSpeed, toggle } = replay
  if (!count) return null
  return <section className="replay" aria-label="Simulation replay controls">
    <div className="replay-buttons">
      <button type="button" className="icon-button" title="Reset" aria-label="Reset" onClick={() => seek(0)} disabled={index === 0}><RotateCcw size={17} /></button>
      <button type="button" className="icon-button" title="Previous step" aria-label="Previous step" onClick={() => seek(index - 1)} disabled={index === 0}><ChevronLeft size={20} /></button>
      <button type="button" className="primary playback" onClick={toggle} disabled={last === 0}>
        {playing ? <Pause size={16} /> : <Play size={16} />}{playing ? 'Pause' : index > 0 && index < last ? 'Resume' : 'Play'}
      </button>
      <button type="button" className="icon-button" title="Next step" aria-label="Next step" onClick={() => seek(index + 1)} disabled={index === last}><ChevronRight size={20} /></button>
    </div>
    <label className="scrubber"><span>Step <b>{index + 1}</b> / {count}</span>
      <input type="range" min={0} max={last || 1} value={index} onChange={e => seek(Number(e.target.value))}
        disabled={last === 0} aria-label="Scrub simulation steps" /></label>
    <label className="speed"><span>{speed.toFixed(1)}×</span><input type="range" min={0.5} max={4} step={0.5}
      value={speed} onChange={e => setSpeed(Number(e.target.value))} aria-label="Playback speed" /></label>
  </section>
}

export function EventStrip({ step }: { step?: TraceStep<unknown> }) {
  return <div className="event-strip"><span className="event-name">{step?.event.replaceAll('_', ' ') ?? 'REPLAY'}</span>
    <span>{step?.description ?? 'Run an experiment to capture a trace.'}</span></div>
}

export function ExperimentError({ error }: { error: string }) {
  return error ? <div className="error" role="alert"><TriangleAlert size={18} />{error}</div> : null
}

export function Panel({ title, children, extra }: { title: string; children: ReactNode; extra?: ReactNode }) {
  return <section className="panel"><div className="panel-top"><h2>{title}</h2>{extra}</div>
    <div className="panel-body">{children}</div></section>
}

export function Tabs<T extends string>({ value, options, onChange }: {
  value: T; options: Record<T, string>; onChange: (selected: T) => void
}) {
  return <div className="module-tabs" aria-label="Module views">
    {(Object.keys(options) as T[]).map(key => <button type="button" key={key} aria-pressed={key === value}
      className={'subtle ' + (key === value ? 'module-tab-active' : '')} onClick={() => onChange(key)}>{options[key]}</button>)}
  </div>
}

export function MetricsGrid({ items }: { items: [string, string | number][] }) {
  return <div className="metrics">{items.map(([label, value]) =>
    <div className="metric" key={label}><span>{label}</span><strong>{value}</strong></div>)}</div>
}

export const formatTime = (n: number) => n.toFixed(3)
