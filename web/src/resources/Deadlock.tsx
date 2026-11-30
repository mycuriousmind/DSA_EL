import { useEffect, useState } from 'react'
import { Background, MarkerType, Position, ReactFlow, type Edge, type Node } from '@xyflow/react'
import '@xyflow/react/dist/style.css'
import { EventStrip, ExperimentError, MetricsGrid, Panel, ReplayBar, Tabs, useExperiment } from './client'

type Mode = 'detect' | 'banker' | 'recover'
type Strategy = 'TERMINATE_ONE' | 'TERMINATE_ALL' | 'PREEMPT'
interface Matrix { available: number[]; allocation: number[][]; demand: number[][] }
interface Check { safe: boolean; work: number[]; finish: boolean[]; sequence: number[]; unfinished: number[] }
interface GraphState { current: number | null; cycle: number[]; path: number[] }
interface Graph {
  processes: number; totals: number[]; cycle: number[]; interpretation: string
  edges: { source: number; target: number; units: number; request: boolean }[]
}
interface View { matrix: Matrix; check: Check | null; graph: GraphState | null; pid: number | null }
interface Scenario { matrix: Matrix; check: Check }
interface Result { before: Scenario; after: Scenario; reason: string | null; applied: boolean | null; graph: Graph | null }
const modes = { detect: 'Detection', banker: 'Banker’s Algorithm', recover: 'Recovery' } as const
const cycle: Matrix = { available: [0, 0], allocation: [[1, 0], [0, 1]], demand: [[0, 1], [1, 0]] }
const multi: Matrix = { ...cycle, available: [0, 1] }
const textbook: Matrix = {
  available: [3, 3, 2],
  allocation: [[0, 1, 0], [2, 0, 0], [3, 0, 2], [2, 1, 1], [0, 0, 2]],
  demand: [[7, 5, 3], [3, 2, 2], [9, 0, 2], [2, 2, 2], [4, 3, 3]],
}
const label = (pid: number) => 'P' + pid
const sequence = (list: number[]) => list.length ? list.map(label).join(' → ') : '—'
const value = (n: number) => Number.isNaN(n) ? '' : n

export function DeadlockDashboard() {
  const [mode, setMode] = useState<Mode>('detect')
  return <><Tabs options={modes} value={mode} onChange={setMode} /><DeadlockExperiment key={mode} mode={mode} /></>
}

function inputFor(mode: Mode, m: Matrix, options: object = {}) {
  return {
    available: m.available, allocation: m.allocation,
    [mode === 'banker' ? 'max' : 'request']: m.demand, ...options,
  }
}

function DeadlockExperiment({ mode }: { mode: Mode }) {
  const banker = mode === 'banker', recover = mode === 'recover'
  const base = banker ? textbook : cycle
  const [matrix, setMatrix] = useState(base)
  const [claim, setClaim] = useState(false)
  const [claimRows, setClaimRows] = useState(() => base.available.map(() => 0))
  const [pid, setPid] = useState(0)
  const [chooseVictim, setChooseVictim] = useState(false)
  const [strategy, setStrategy] = useState<Strategy>('TERMINATE_ONE')
  const [resource, setResource] = useState(0)
  const [amount, setAmount] = useState(1)
  const { data, busy, error, run, step, replay } = useExperiment<Result, View, { safe: boolean; unfinished: number }>()
  useEffect(() => {
    void run('deadlock/' + mode, inputFor(mode, base, recover ? { recovery: { strategy: 'TERMINATE_ONE' } } : {}))
  }, [mode, base, recover, run])
  const width = matrix.available.length, height = matrix.allocation.length

  function execute() {
    const options = banker && claim ? { claim: { pid, resources: claimRows } }
      : recover ? { recovery: { strategy, ...(chooseVictim && strategy !== 'TERMINATE_ALL' ? { pid } : {}), resource, amount } }
      : {}
    void run('deadlock/' + mode, inputFor(mode, matrix, options))
  }

  function sample(next: Matrix, unsafe = false) {
    setMatrix(next)
    setClaim(unsafe)
    setClaimRows(unsafe ? [3, 3, 0] : next.available.map(() => 0))
    setPid(unsafe ? 4 : 0); setChooseVictim(false); setStrategy('TERMINATE_ONE'); setResource(0); setAmount(1)
    const options = unsafe ? { claim: { pid: 4, resources: [3, 3, 0] } }
      : recover ? { recovery: { strategy: 'TERMINATE_ONE' } } : {}
    void run('deadlock/' + mode, inputFor(mode, next, options))
  }

  function resize(axis: 'p' | 'r', add: boolean) {
    if (axis === 'p') {
      const change = (rows: number[][]) => add ? [...rows, Array<number>(width).fill(0)] : rows.slice(0, -1)
      setMatrix({ ...matrix, allocation: change(matrix.allocation), demand: change(matrix.demand) })
      if (!add) setPid(Math.min(pid, height - 2))
    } else {
      const change = (row: number[]) => add ? [...row, 0] : row.slice(0, -1)
      setMatrix({ available: change(matrix.available), allocation: matrix.allocation.map(change), demand: matrix.demand.map(change) })
      setClaimRows(change(claimRows))
      if (!add) setResource(Math.min(resource, width - 2))
    }
  }

  function update(key: 'allocation' | 'demand', row: number, col: number, units: number) {
    setMatrix(current => ({
      ...current, [key]: current[key].map((entries, p) => p === row
        ? entries.map((entry, r) => r === col ? units : entry) : entries),
    }))
  }

  const result = data?.result
  const safeLabel = banker ? 'Safe' : 'No deadlock'
  const unsafeLabel = banker ? 'Unsafe' : 'Deadlocked'
  return <><div className="workbench resource-workbench">
    <Panel title="Resource matrices">
      <form className="settings-body module-form" onSubmit={e => { e.preventDefault(); execute() }}>
        <div className="module-buttons">
          <button type="button" className="subtle" onClick={() => sample(base)}>Load sample</button>
          {mode === 'detect' && <button type="button" className="subtle" onClick={() => sample(multi)}>Multi-instance sample</button>}
          {banker && <button type="button" className="subtle" onClick={() => sample(textbook, true)}>Unsafe request sample</button>}
        </div>
        <div className="module-buttons">
          <button type="button" className="subtle" disabled={height === 16} onClick={() => resize('p', true)}>Add process</button>
          <button type="button" className="subtle" disabled={height === 1} onClick={() => resize('p', false)}>Remove last process</button>
          <button type="button" className="subtle" disabled={width === 16} onClick={() => resize('r', true)}>Add resource</button>
          <button type="button" className="subtle" disabled={width === 1} onClick={() => resize('r', false)}>Remove last resource</button>
        </div>
        <VectorEditor name="Available" entries={matrix.available}
          change={(column, units) => setMatrix({ ...matrix, available: matrix.available.map((n, i) => i === column ? units : n) })} />
        <MatrixEditor name="Allocation" rows={matrix.allocation} change={(row, col, units) => update('allocation', row, col, units)} />
        <MatrixEditor name={banker ? 'Max' : 'Request'} rows={matrix.demand} change={(row, col, units) => update('demand', row, col, units)} />
        {banker && <><label className="check"><input type="checkbox" checked={claim} onChange={e => setClaim(e.target.checked)} /> Evaluate resource request</label>
          {claim && <>
            <label className="field"><span>Requesting PID</span><input type="number" required min={0} max={height - 1} value={value(pid)} onChange={e => setPid(e.target.valueAsNumber)} /></label>
            <VectorEditor name="Requested units" entries={claimRows}
              change={(col, units) => setClaimRows(claimRows.map((n, i) => i === col ? units : n))} />
          </>}</>}
        {recover && <>
          <label className="field"><span>Strategy</span><select value={strategy} onChange={e => setStrategy(e.target.value as Strategy)}>
            <option value="TERMINATE_ONE">Terminate one</option><option value="TERMINATE_ALL">Terminate all deadlocked</option><option value="PREEMPT">Preempt resources</option>
          </select></label>
          {strategy !== 'TERMINATE_ALL' && <label className="check"><input type="checkbox" checked={chooseVictim}
            onChange={e => setChooseVictim(e.target.checked)} /> Select victim PID</label>}
          {chooseVictim && strategy !== 'TERMINATE_ALL' && <label className="field"><span>Victim PID</span>
            <input type="number" required min={0} max={height - 1} value={value(pid)} onChange={e => setPid(e.target.valueAsNumber)} /></label>}
          {strategy === 'PREEMPT' && <div className="field-row">
            <label className="field"><span>Resource</span><input type="number" required min={0} max={width - 1}
              value={value(resource)} onChange={e => setResource(e.target.valueAsNumber)} /></label>
            <label className="field"><span>Units</span><input type="number" required min={1} max={1000000}
              value={value(amount)} onChange={e => setAmount(e.target.valueAsNumber)} /></label>
          </div>}
        </>}
        <button className="primary" disabled={busy}>{busy ? 'Running engine…' : banker ? 'Check safety' : recover ? 'Run recovery' : 'Detect deadlock'}</button>
      </form>
    </Panel>
    <div className="results" aria-busy={busy}>
      <ExperimentError error={error} />
      {result && <MetricsGrid items={[
        ['Final matrix verdict', result.after.check.safe ? safeLabel : unsafeLabel],
        ['Unfinished processes', result.after.check.unfinished.length],
        ...(result.applied === null ? [] : [[banker ? 'Request' : 'Recovery', result.applied ? 'Applied' : 'Denied'] as [string, string]]),
      ]} />}
      {result?.graph && <Panel title={recover ? 'Resource allocation graph before recovery' : 'Resource allocation graph'}>
        <ResourceGraph graph={result.graph} state={step?.state.graph} />
        <p className="muted module-note">{result.graph.interpretation}</p>
        <p className="muted module-note">Dashed: request · Solid: allocation · Red: cycle</p>
      </Panel>}
      <Panel title={banker ? 'Safety trace' : 'Detection trace'}>
        {step && <>
          <dl className="vector-stats">
            <div><dt>Available</dt><dd>{step.state.matrix.available.join(', ')}</dd></div>
            {step.state.graph && <div><dt>DFS stack</dt><dd>{step.state.graph.path.length ? step.state.graph.path.map(vertex =>
              vertex < step.state.matrix.allocation.length ? label(vertex) : 'R' + (vertex - step.state.matrix.allocation.length)).join(' → ') : '—'}</dd></div>}
            {step.state.check && <>
              <div><dt>Work</dt><dd>{step.state.check.work.join(', ')}</dd></div>
              <div><dt>Finish</dt><dd>{step.state.check.finish.map(done => done ? 'yes' : 'no').join(', ')}</dd></div>
              <div><dt>Sequence so far</dt><dd>{sequence(step.state.check.sequence)}</dd></div>
            </>}
          </dl>
          <MatrixTable matrix={step.state.matrix} demandName={banker ? 'Need' : 'Request'} />
        </>}
        <EventStrip step={step} />
      </Panel>
      {result && <Panel title={recover || result.applied !== null ? 'Before and after' : 'Final result'}>
        {result.reason && <p className="module-note">{result.reason}</p>}
        <div className="scenario-grid">
          {(recover || result.applied !== null ? [['Before', result.before], ['After', result.after]] as const
            : [['Result', result.after]] as const).map(([title, scenario]) =>
            <div key={title}><h3>{title} · {scenario.check.safe ? safeLabel : unsafeLabel}</h3>
              <dl className="vector-stats">
                <div><dt>Available</dt><dd>{scenario.matrix.available.join(', ')}</dd></div>
                <div><dt>{banker && scenario.check.safe ? 'Safe sequence' : 'Completion order'}</dt><dd>{sequence(scenario.check.sequence)}</dd></div>
                <div><dt>Unfinished</dt><dd>{scenario.check.unfinished.map(label).join(', ') || '—'}</dd></div>
              </dl>
              {(recover || result.applied !== null) && <MatrixTable matrix={scenario.matrix} demandName={banker ? 'Need' : 'Request'} />}
            </div>)}
        </div>
      </Panel>}
    </div>
  </div><ReplayBar replay={replay} /></>
}

function VectorEditor({ name, entries, change }: { name: string; entries: number[]; change: (col: number, units: number) => void }) {
  return <div className="table-scroll"><table className="editor matrix-editor">
    <caption>{name}</caption><thead><tr>{entries.map((_, col) => <th key={col}>R{col}</th>)}</tr></thead>
    <tbody><tr>{entries.map((units, col) => <td key={col}><input aria-label={name + ' R' + col} type="number" min={0} max={1000000} required
      value={value(units)} onChange={e => change(col, e.target.valueAsNumber)} /></td>)}</tr></tbody>
  </table></div>
}

function MatrixEditor({ name, rows, change }: { name: string; rows: number[][]; change: (row: number, col: number, units: number) => void }) {
  return <div className="table-scroll"><table className="editor matrix-editor">
    <caption>{name}</caption><thead><tr><th>PID</th>{rows[0].map((_, col) => <th key={col}>R{col}</th>)}</tr></thead>
    <tbody>{rows.map((row, pid) => <tr key={pid}><th scope="row">P{pid}</th>{row.map((units, col) =>
      <td key={col}><input aria-label={name + ' P' + pid + ' R' + col} type="number" min={0} max={1000000} required
        value={value(units)} onChange={e => change(pid, col, e.target.valueAsNumber)} /></td>)}</tr>)}</tbody>
  </table></div>
}

function MatrixTable({ matrix, demandName }: { matrix: Matrix; demandName: string }) {
  return <div className="table-scroll"><table className="result-table"><thead><tr><th>PID</th><th>Allocation</th><th>{demandName}</th></tr></thead>
    <tbody>{matrix.allocation.map((entry, pid) => <tr key={pid}><th>P{pid}</th><td>{entry.join(', ')}</td>
      <td>{matrix.demand[pid].join(', ')}</td></tr>)}</tbody></table></div>
}

function ResourceGraph({ graph, state }: { graph: Graph; state?: GraphState | null }) {
  const cycleIds = state ? state.cycle : graph.cycle
  const classes = (id: number) => cycleIds.includes(id) ? ' rag-cycle' : state?.current === id ? ' rag-active' : ''
  const layoutHeight = 76 * (Math.max(graph.processes, graph.totals.length) - 1)
  const nodes: Node[] = [
    ...Array.from({ length: graph.processes }, (_, id) => ({
      id: String(id), position: { x: 0, y: id * 76 }, sourcePosition: Position.Right, targetPosition: Position.Right,
      data: { label: 'P' + id }, className: 'rag-process' + classes(id),
    })),
    ...graph.totals.map((units, i) => {
      const id = graph.processes + i
      return {
        id: String(id), position: { x: 255, y: i * 76 }, sourcePosition: Position.Left, targetPosition: Position.Left,
        className: 'rag-resource' + classes(id),
        data: { label: <span>R{i}<small>{units <= 8 ? '•'.repeat(units) || '0 units' : units + ' units'}</small></span> },
      }
    }),
  ]
  const edges: Edge[] = graph.edges.map(({ source, target, units, request }) => {
    const inCycle = cycleIds.some((vertex, i) => vertex === source && cycleIds[i + 1] === target)
    const color = inCycle ? '#e96676' : request ? '#899fbd' : '#44b9ab'
    return {
      id: source + '-' + target, source: String(source), target: String(target), label: String(units),
      type: 'default', markerEnd: { type: MarkerType.ArrowClosed, color },
      style: { stroke: color, strokeWidth: inCycle ? 3 : 1.5, strokeDasharray: request ? '5 4' : undefined },
    }
  })
  return <div className="rag-diagram" style={{ height: Math.max(245, Math.min(495, layoutHeight + 98)) }}
    aria-label="Resource allocation graph">
    <ReactFlow nodes={nodes} edges={edges} fitView fitViewOptions={{ padding: 0.16, maxZoom: 1.1 }}
      nodesDraggable={false} nodesConnectable={false} elementsSelectable={false} preventScrolling={false}>
      <Background gap={18} size={1} color="var(--line)" />
    </ReactFlow>
  </div>
}
