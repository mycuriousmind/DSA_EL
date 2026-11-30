import type { Process, Simulation, Step } from './simulation'

const palette = ['#54d6c7', '#ad9afa', '#f0b66d', '#79aaff', '#eb89ae', '#a6cd7f']
export const processColor = (pid: number) => palette[(pid + palette.length - 1) % palette.length]
export const pidLabel = (pid: number) => 'P' + pid
const number = new Intl.NumberFormat('en', { maximumFractionDigits: 2 })

export function Metrics({ data }: { data: Simulation | null }) {
  const m = data?.metrics
  const cards = [
    ['Avg. waiting', m && number.format(m.average_waiting), 'ticks'],
    ['Avg. turnaround', m && number.format(m.average_turnaround), 'ticks'],
    ['Avg. response', m && number.format(m.average_response), 'ticks'],
    ['CPU utilization', m && number.format(m.cpu_utilization * 100), '%'],
  ] as const
  return <div className="metrics" aria-label="Full run metrics">
    {cards.map(([label, value, unit]) => <div className="metric" key={label}>
      <span>{label}</span><strong>{value ?? '—'}{value != null && <small>{unit}</small>}</strong>
    </div>)}
  </div>
}

export function Timeline({ data, step }: { data: Simulation | null; step: Step | undefined }) {
  if (!data || !data.result.gantt.length) {
    return <div className="empty">Run a workload with timed CPU bursts to populate the timeline.</div>
  }
  const { gantt } = data.result
  const end = data.metrics.makespan
  const subdivisions = Math.min(end, 8)
  const ticks = Array.from({ length: subdivisions + 1 }, (_, index) => (
    Math.round(index * end / subdivisions)
  ))
  const clock = step?.t ?? 0
  return <>
    <div className="gantt" aria-label={'CPU timeline, replay at tick ' + clock}>
      <div className="gantt-scale">
        {ticks.map(tick => <span key={tick} style={{ left: (tick / end * 100) + '%' }}>{tick}</span>)}
      </div>
      <div className="gantt-track">
        {gantt.map(segment => {
          const color = segment.pid === undefined ? undefined : processColor(segment.pid)
          const text = segment.pid === undefined ? segment.kind : pidLabel(segment.pid)
          const elapsed = Math.max(0, Math.min(clock, segment.end) - segment.start)
          return <div className={'segment segment-' + segment.kind.toLowerCase()}
            key={segment.start} style={{ flexGrow: segment.end - segment.start, color }}
            title={text + ' · ticks ' + segment.start + '–' + segment.end}>
            <div className="elapsed" style={{ width: (elapsed / (segment.end - segment.start) * 100) + '%' }} />
            <span>{text}</span>
          </div>
        })}
        <div className="playhead" style={{ left: (clock / end * 100) + '%' }} />
      </div>
    </div>
    <div className="legend">
      {[...new Set(gantt.flatMap(segment => segment.pid === undefined ? [] : [segment.pid]))]
        .map(pid => <span key={pid}><i style={{ background: processColor(pid) }} />{pidLabel(pid)}</span>)}
      {gantt.some(segment => segment.kind === 'CS') && <span><i className="swatch-switch" />Context switch</span>}
      {gantt.some(segment => segment.kind === 'IDLE') && <span><i className="swatch-idle" />Idle</span>}
      <span className="legend-clock">t = {clock} / {end} ticks</span>
    </div>
  </>
}

export function PidChip({ pid }: { pid: number }) {
  return <span className="pid-chip" style={{ color: processColor(pid) }}>{pidLabel(pid)}</span>
}

export function Queues({ step }: { step?: Step }) {
  const state = step?.state
  return <div className="queue-grid">
    {([
      ['Running', state?.running == null ? [] : [state.running]],
      ['Ready', state?.ready ?? []],
      ['Waiting', state?.waiting ?? []],
      ['Terminated', state?.terminated ?? []],
    ] as const).map(([label, pids]) => <div className="queue" key={label}>
      <span className="muted">{label}</span>
      <div className="chips">{pids.length ? pids.map(pid => <PidChip key={pid} pid={pid} />) : <span className="muted">—</span>}</div>
    </div>)}
    {state?.queues.map(queue => queue.heap || queue.head !== undefined || state.queues.length > 1
      ? <details className="queue-detail" key={queue.level}>
          <summary>{state.queues.length > 1 ? 'Level ' + queue.level + ' · ' : ''}
            {queue.heap ? 'Ready heap' : queue.head !== undefined ? 'Circular ready queue' : 'FIFO ready queue'}</summary>
          {queue.head !== undefined && <p>Head {queue.head} · Tail {queue.tail} · Capacity {queue.capacity}</p>}
          <div className="chips">{queue.items.length
            ? queue.items.map(pid => <PidChip key={pid} pid={pid} />)
            : <span className="muted">Empty</span>}</div>
        </details>
      : null)}
  </div>
}

export function ProcessTable({ processes, selected, onSelect }: {
  processes: Process[]
  selected: number | null
  onSelect: (pid: number) => void
}) {
  if (!processes.length) return <div className="empty">No process records at this replay position.</div>
  return <div className="table-scroll"><table className="result-table">
    <thead><tr><th>Process</th><th>State</th><th>Waiting</th><th>Turnaround</th><th>Response</th></tr></thead>
    <tbody>{processes.map(p => <tr key={p.pid} className={selected === p.pid ? 'selected-row' : ''}>
      <th><button className="text-button" onClick={() => onSelect(p.pid)} aria-pressed={selected === p.pid}>
        <PidChip pid={p.pid} /></button></th>
      <td><span className={'state state-' + p.state.toLowerCase()}>{p.state.toLowerCase()}</span></td>
      <td>{p.waiting}</td><td>{p.turnaround ?? '—'}</td><td>{p.response ?? '—'}</td>
    </tr>)}</tbody>
  </table></div>
}
