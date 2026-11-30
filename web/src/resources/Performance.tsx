import { useEffect, useState } from 'react'
import { Bar, BarChart, CartesianGrid, Legend, Line, LineChart, ResponsiveContainer, Tooltip, XAxis, YAxis } from 'recharts'
import { initialConfig, samples, type Simulation, type Step } from '../simulation'
import { Queues } from '../Visuals'
import { Frames, type MemoryView } from './Memory'
import { EventStrip, ExperimentError, formatTime, Panel, ReplayBar, Tabs, useExperiment } from './client'

type Mode = 'showdown' | 'compare' | 'structures'
const modes = { showdown: 'DSA Showdown', compare: 'CPU Comparison', structures: 'Live Structures' } as const
type Kind = 'QUEUE' | 'PRIORITY' | 'LRU'
interface Implementation {
  name: string; complexity: string; milliseconds: number; checksum: number
  comparisons: number; swaps: number; pointer_moves: number; node_visits: number; operations: number
}
interface Point { n: number; implementations: Implementation[] }
interface Comparison {
  comparison: { algorithm: string; milliseconds: number; metrics: Simulation['metrics'] }[]
}
const tooltip = { background: 'var(--surface)', border: '1px solid var(--line)', color: 'var(--text)' }
const axis = { fill: 'var(--muted)', fontSize: 12 }
const format = new Intl.NumberFormat()

export function PerformanceDashboard() {
  const [mode, setMode] = useState<Mode>('showdown')
  return <><Tabs options={modes} value={mode} onChange={setMode} />
    {mode === 'showdown' ? <Showdown /> : mode === 'compare' ? <ComparisonPanel /> : <Structures />}</>
}

function Showdown() {
  const [kind, setKind] = useState<Kind>('QUEUE')
  const [n, setN] = useState(10000)
  const { data, busy, error, run, step, replay } = useExperiment<{ points: Point[] }, Point, { working_set_limit: number }>()
  useEffect(() => { void run('showdown/showdown', { kind: 'QUEUE', n: 10000 }) }, [run])
  const points = data?.result.points ?? []
  const names = points[0]?.implementations.map(row => row.name)
  return <><div className="workbench resource-workbench">
    <Panel title="Benchmark workload">
      <form className="settings-body module-form" onSubmit={e => { e.preventDefault(); void run('showdown/showdown', { kind, n }) }}>
        <label className="field"><span>Matchup</span><select value={kind} onChange={e => setKind(e.target.value as Kind)}>
          <option value="QUEUE">Array vs. linked queue</option><option value="PRIORITY">Sorted array vs. binary heap</option>
          <option value="LRU">List scan vs. hashed LRU</option>
        </select></label>
        <label className="field"><span>Workload size</span><select value={n} onChange={e => setN(Number(e.target.value))}>
          {[100, 1000, 10000, 100000].map(size => <option key={size} value={size}>{format.format(size)}</option>)}
        </select></label>
        <button type="button" className="subtle" onClick={() => { setKind('QUEUE'); setN(10000); void run('showdown/showdown', { kind: 'QUEUE', n: 10000 }) }}>Load sample</button>
        <button className="primary" disabled={busy}>{busy ? 'Running engine…' : 'Run benchmark'}</button>
      </form>
    </Panel>
    <div className="results" aria-busy={busy}>
      <ExperimentError error={error} />
      <Panel title="Operations by workload size">
        {names ? <ResponsiveContainer width="100%" height={265} minWidth={0}>
          <LineChart data={points.map(p => ({ n: p.n, first: p.implementations[0].operations, second: p.implementations[1].operations }))}>
            <CartesianGrid vertical={false} stroke="var(--line)" strokeDasharray="3 4" />
            <XAxis dataKey="n" tick={axis} tickFormatter={n => format.format(n)} />
            <YAxis tick={axis} width={70} tickFormatter={n => format.format(n)} />
            <Tooltip contentStyle={tooltip} formatter={n => format.format(Number(n))} /><Legend />
            <Line name={names[0]} dataKey="first" stroke="#ad9afa" strokeWidth={2} isAnimationActive={false} />
            <Line name={names[1]} dataKey="second" stroke="#54d6c7" strokeWidth={2} isAnimationActive={false} />
          </LineChart>
        </ResponsiveContainer> : <p className="muted">{busy ? 'Measuring both implementations…' : 'Run a benchmark to compare operation counts.'}</p>}
        {data && <p className="muted module-note">Both implementations use the same input and a working-set limit of {data.metrics.working_set_limit} entries.</p>}
      </Panel>
      <Panel title="Benchmark snapshot" extra={step && <span className="panel-meta">N = {format.format(step.state.n)}</span>}>
        {step && <div className="table-scroll"><table className="result-table"><thead><tr><th>Measurement</th>
          {step.state.implementations.map(row => <th key={row.name}>{row.name}</th>)}</tr></thead>
          <tbody>
            {([
              ['Operations', 'operations'], ['Comparisons', 'comparisons'], ['Swaps', 'swaps'],
              ['Moves', 'pointer_moves'], ['Node visits', 'node_visits'], ['Checksum', 'checksum'],
            ] as const).map(([label, key]) => <tr key={key}><th>{label}</th>
              {step.state.implementations.map(row => <td key={row.name}>{format.format(row[key])}</td>)}</tr>)}
            <tr><th>Engine ms</th>{step.state.implementations.map(row => <td key={row.name}>{formatTime(row.milliseconds)}</td>)}</tr>
            <tr><th>Complexity</th>{step.state.implementations.map(row => <td key={row.name}>{row.complexity}</td>)}</tr>
          </tbody>
        </table></div>}
        <EventStrip step={step} />
      </Panel>
    </div>
  </div><ReplayBar replay={replay} /></>
}

function ComparisonPanel() {
  const [sample, setSample] = useState<keyof typeof samples>('staggered')
  const [cost, setCost] = useState(0)
  const { data, busy, error, run } = useExperiment<Comparison, never>()
  useEffect(() => { void run('scheduling/compare', { processes: samples.staggered.processes }) }, [run])
  const rows = data?.result.comparison
  return <div className="workbench resource-workbench">
    <Panel title="Shared CPU workload">
      <form className="settings-body module-form" onSubmit={e => {
        e.preventDefault()
        void run('scheduling/compare', { processes: samples[sample].processes }, { context_switch_cost: cost })
      }}>
        <label className="field"><span>Sample workload</span><select value={sample} onChange={e => setSample(e.target.value as typeof sample)}>
          {Object.entries(samples).map(([key, item]) => <option value={key} key={key}>{item.label}</option>)}
        </select></label>
        <label className="field"><span>Context switch cost</span><input type="number" min={0} max={100} required
          value={cost} onChange={e => setCost(Number(e.target.value))} /></label>
        <button className="primary" disabled={busy}>{busy ? 'Running engine…' : 'Compare schedulers'}</button>
      </form>
    </Panel>
    <div className="results" aria-busy={busy}><ExperimentError error={error} />
      <Panel title="Average process timing">
        {rows ? <ResponsiveContainer width="100%" height={255} minWidth={0}>
          <BarChart data={rows.map(row => ({
            algorithm: row.algorithm, Waiting: row.metrics.average_waiting,
            Response: row.metrics.average_response, Turnaround: row.metrics.average_turnaround,
          }))}>
            <CartesianGrid vertical={false} stroke="var(--line)" strokeDasharray="3 4" />
            <XAxis dataKey="algorithm" tick={axis} /><YAxis tick={axis} width={40} />
            <Tooltip contentStyle={tooltip} /><Legend />
            <Bar dataKey="Waiting" fill="#54d6c7" isAnimationActive={false} />
            <Bar dataKey="Turnaround" fill="#ad9afa" isAnimationActive={false} />
            <Bar dataKey="Response" fill="#f0b66d" isAnimationActive={false} />
          </BarChart>
        </ResponsiveContainer> : <p className="muted">{busy ? 'Running comparisons…' : 'Run a comparison to see timing metrics.'}</p>}
      </Panel>
      {rows && <Panel title="Same-workload results">
        <div className="table-scroll"><table className="result-table"><thead><tr><th>Policy</th><th>Waiting</th><th>Turnaround</th>
          <th>Response</th><th>CPU use</th><th>Processes/tick</th><th>Engine ms</th></tr></thead>
          <tbody>{rows.map(({ algorithm, metrics: m, milliseconds }) => <tr key={algorithm}><th>{algorithm}</th>
            <td>{m.average_waiting.toFixed(2)}</td><td>{m.average_turnaround.toFixed(2)}</td><td>{m.average_response.toFixed(2)}</td>
            <td>{(m.cpu_utilization * 100).toFixed(1)}%</td><td>{m.throughput.toFixed(3)}</td><td>{formatTime(milliseconds)}</td>
          </tr>)}</tbody></table></div>
      </Panel>}
    </div>
  </div>
}

type Structure = 'heap' | 'ring' | 'lru'
function Structures() {
  const [structure, setStructure] = useState<Structure>('heap')
  const { run, step, busy, error, replay } = useExperiment<unknown, Step['state'] | MemoryView>()
  function choose(next: Structure) {
    setStructure(next)
    if (next === 'lru') {
      void run('memory/paging', { frames: 3, references: [7, 0, 1, 2, 0, 3, 0, 4, 2] }, { algorithm: 'LRU' })
    } else {
      void run('scheduling/simulate', { processes: samples.staggered.processes.map(p => ({ ...p, arrival: 0 })) },
        { ...initialConfig, algorithm: next === 'heap' ? 'SJF' : 'RR' })
    }
  }
  useEffect(() => {
    void run('scheduling/simulate', { processes: samples.staggered.processes.map(p => ({ ...p, arrival: 0 })) }, { algorithm: 'SJF' })
  }, [run])
  const memory = step && 'frames' in step.state ? step.state : null
  const scheduling = step && 'queues' in step.state ? { ...step, state: step.state } : null
  const heap = scheduling?.state.queues[0]?.heap
  function heapNode(index: number) {
    const entry = heap?.[index]
    if (!entry) return null
    return <li><span className="tree-node">P{entry.pid} · key {entry.key}</span>
      {heap && heap[index * 2 + 1] && <ul>{heapNode(index * 2 + 1)}{heapNode(index * 2 + 2)}</ul>}</li>
  }
  return <><div className="workbench resource-workbench">
    <Panel title="Replay a structure">
      <div className="settings-body module-form">
        <label className="field"><span>Structure</span><select value={structure} onChange={e => choose(e.target.value as Structure)}>
          <option value="heap">Binary heap</option><option value="ring">Circular queue</option><option value="lru">LRU list</option>
        </select></label>
        <button className="subtle" disabled={busy} onClick={() => choose(structure)}>Load sample</button>
      </div>
    </Panel>
    <div className="results"><ExperimentError error={error} />
      <Panel title="Live structure">
        {memory && <Frames view={memory} />}
        {scheduling && <Queues step={scheduling} />}
        {heap && <><h3 className="module-note">Heap array</h3>
          <div className="chips">{heap.length ? heap.map(entry => <span key={entry.pid} className="tree-node">P{entry.pid} · {entry.key}</span>) : <span className="muted">Empty</span>}</div>
          <h3 className="module-note">Heap tree</h3><div className="tree-scroll"><ul className="buddy-tree">{heapNode(0)}</ul></div></>}
        <EventStrip step={step} />
      </Panel>
      <Panel title="Complexity reference"><div className="table-scroll"><table className="result-table">
        <thead><tr><th>Structure</th><th>Operation</th><th>Time</th></tr></thead>
        <tbody><tr><th>Binary heap</th><td>Insert or extract</td><td>O(log n)</td></tr>
          <tr><th>Circular queue</th><td>Enqueue or dequeue</td><td>O(1)</td></tr>
          <tr><th>Hash + doubly linked list</th><td>Locate and promote page</td><td>O(1) average</td></tr>
          <tr><th>Adjacency list</th><td>Depth-first traversal</td><td>O(V + E)</td></tr></tbody>
      </table></div></Panel>
    </div>
  </div><ReplayBar replay={replay} /></>
}
