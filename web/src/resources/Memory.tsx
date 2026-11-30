import { useEffect, useState } from 'react'
import { Plus, Trash2 } from 'lucide-react'
import { processColor, PidChip } from '../Visuals'
import { EventStrip, ExperimentError, formatTime, MetricsGrid, Panel, ReplayBar, Tabs, useExperiment } from './client'

type Mode = 'contiguous' | 'buddy' | 'paging'
type Operation = { op: 'ALLOC' | 'FREE'; pid: number; size: number }
interface MemoryMetrics {
  total: number; free_units: number; allocated_units: number; largest_free: number
  internal_fragmentation: number; external_fragmentation: number; failures: number
  hits: number; faults: number; hit_ratio: number
}
interface Block { address: number; size: number; pid: number | null; requested: number; node: number }
export interface MemoryView {
  frames: (number | null)[]; order: number[]; slot: number | null; page: number | null
  victim: number | null; blocks: Block[]; metrics: MemoryMetrics
  free_orders: { size: number; addresses: number[] }[]
}
interface MemoryResult {
  policy: string
  comparison: { policy: string; metrics: MemoryMetrics; milliseconds: number }[]
  belady?: { frames: number[]; faults: number[] }
}
const modes = { contiguous: 'Contiguous', buddy: 'Buddy System', paging: 'Paging' } as const
const standard = '7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2, 1, 2, 0, 1, 7, 0, 1'
const anomaly = '1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5'
const alloc = (pid: number, size: number): Operation => ({ op: 'ALLOC', pid, size })
const free = (pid: number): Operation => ({ op: 'FREE', pid, size: 0 })
const contiguousOps = [alloc(1, 30), alloc(2, 10), alloc(3, 15), alloc(4, 10), free(1), free(3), alloc(5, 12)]
const buddyOps = [alloc(1, 10), alloc(2, 7), alloc(3, 18), free(1), free(2), free(3)]
const value = (n: number) => Number.isNaN(n) ? '' : n

export function MemoryDashboard() {
  const [mode, setMode] = useState<Mode>('contiguous')
  return <><Tabs options={modes} value={mode} onChange={setMode} /><MemoryExperiment key={mode} mode={mode} /></>
}

function MemoryExperiment({ mode }: { mode: Mode }) {
  const paging = mode === 'paging', buddy = mode === 'buddy'
  const baseOps = buddy ? buddyOps : contiguousOps
  const baseTotal = buddy ? 64 : 100
  const [ops, setOps] = useState(baseOps)
  const [total, setTotal] = useState(baseTotal)
  const [minimum, setMinimum] = useState(1)
  const [policy, setPolicy] = useState('FIRST')
  const [algorithm, setAlgorithm] = useState('LRU')
  const [frames, setFrames] = useState(3)
  const [references, setReferences] = useState(standard)
  const experiment = useExperiment<MemoryResult, MemoryView, MemoryMetrics>()
  const { run, step, data, busy, error, setError, replay } = experiment

  useEffect(() => {
    if (paging) void run('memory/paging', { frames: 3, references: standard.split(',').map(Number) }, { algorithm: 'LRU' })
    else void run('memory/' + mode, { total: baseTotal, requests: baseOps })
  }, [run, mode, paging, baseTotal, baseOps])

  function execute() {
    if (paging) {
      const tokens = references.trim() ? references.trim().split(/[\s,]+/) : []
      if (tokens.some(token => !/^\d+$/.test(token) || Number(token) > 2147483647)) {
        setError('Enter non-negative integer pages separated by spaces or commas.')
        return
      }
      void run('memory/paging', { frames, references: tokens.map(Number) }, { algorithm })
    } else {
      void run('memory/' + mode, { total, requests: ops }, { policy, min_block: minimum })
    }
  }

  function sample(useAnomaly = false) {
    if (paging) {
      const value = useAnomaly ? anomaly : standard
      const name = useAnomaly ? 'FIFO' : 'LRU'
      setReferences(value); setFrames(3); setAlgorithm(name)
      void run('memory/paging', { frames: 3, references: value.split(',').map(Number) }, { algorithm: name })
    } else {
      setOps(baseOps); setTotal(baseTotal); setMinimum(1); setPolicy('FIRST')
      void run('memory/' + mode, { total: baseTotal, requests: baseOps })
    }
  }

  const view = step?.state
  const m = view?.metrics
  return <><div className="workbench resource-workbench">
    <Panel title={paging ? 'Page references' : 'Allocation workload'}>
      <form className="settings-body module-form" onSubmit={e => { e.preventDefault(); execute() }}>
        {paging ? <>
          <label className="field"><span>Replacement policy</span><select value={algorithm} onChange={e => setAlgorithm(e.target.value)}>
            <option>FIFO</option><option>LRU</option><option value="OPTIMAL">Optimal</option></select></label>
          <label className="field"><span>Frames</span><input required type="number" min="1" max="64" value={value(frames)} onChange={e => setFrames(e.target.valueAsNumber)} /></label>
          <label className="field"><span>Reference string</span><textarea rows={3} value={references} onChange={e => setReferences(e.target.value)} /></label>
        </> : <>
          <label className="field"><span>Total memory (units)</span><input required type="number" min="1"
            max={buddy ? 4096 : 2147483647} value={value(total)} onChange={e => setTotal(e.target.valueAsNumber)} /></label>
          {buddy ? <label className="field"><span>Minimum block (units)</span><input required type="number" min="1"
            max={value(total)} value={value(minimum)} onChange={e => setMinimum(e.target.valueAsNumber)} /></label> :
            <label className="field"><span>Fit policy</span><select value={policy} onChange={e => setPolicy(e.target.value)}>
              <option value="FIRST">First Fit</option><option value="BEST">Best Fit</option><option value="WORST">Worst Fit</option>
            </select></label>}
          <div className="table-scroll"><table className="editor"><thead><tr><th>Action</th><th>PID</th><th>Size</th><th aria-label="Remove" /></tr></thead>
            <tbody>{ops.map((op, index) => <tr key={index}>
              <td>{op.op === 'ALLOC' ? 'Alloc' : 'Free'}</td>
              <td><input aria-label={'PID for operation ' + (index + 1)} type="number" required min="0" max="2147483647" value={value(op.pid)}
                onChange={e => setOps(rows => rows.map((row, i) => i === index ? { ...row, pid: e.target.valueAsNumber } : row))} /></td>
              <td>{op.op === 'ALLOC' ? <input aria-label={'Size for operation ' + (index + 1)} type="number" required min="1" max="2147483647" value={value(op.size)}
                onChange={e => setOps(rows => rows.map((row, i) => i === index ? { ...row, size: e.target.valueAsNumber } : row))} /> : '—'}</td>
              <td><button type="button" className="icon-button delete" aria-label={'Remove operation ' + (index + 1)}
                onClick={() => setOps(rows => rows.filter((_, i) => i !== index))}><Trash2 size={15} /></button></td>
            </tr>)}</tbody></table></div>
          <div className="module-buttons">
            <button type="button" className="subtle" disabled={ops.length >= 128} onClick={() => setOps([...ops, alloc(1, 8)])}><Plus size={15} /> Allocation</button>
            <button type="button" className="subtle" disabled={ops.length >= 128} onClick={() => setOps([...ops, free(1)])}><Plus size={15} /> Free</button>
          </div>
        </>}
        <div className="module-buttons">
          <button type="button" className="subtle" onClick={() => sample()}>Load sample</button>
          {paging && <button type="button" className="subtle" onClick={() => sample(true)}>Belady demo</button>}
        </div>
        <button className="primary" disabled={busy}>{busy ? 'Running engine…' : 'Run memory simulation'}</button>
      </form>
    </Panel>
    <div className="results" aria-busy={busy}>
      <ExperimentError error={error} />
      {m && <MetricsGrid items={paging ? [['Page hits', m.hits], ['Page faults', m.faults], ['Hit ratio', (m.hit_ratio * 100).toFixed(1) + '%']] :
        [['Allocated', m.allocated_units], ['Free', m.free_units], ['Internal frag.', m.internal_fragmentation], ['External frag.', m.external_fragmentation]]} />}
      <Panel title={paging ? 'Page frames' : 'Memory map'} extra={data && <span className="panel-meta">{data.result.policy}</span>}>
        {view && (paging ? <Frames view={view} /> : <BlockMap blocks={view.blocks} />)}
        <EventStrip step={step} />
      </Panel>
      {buddy && view && <Panel title="Buddy tree and free lists"><BuddyTree view={view} /></Panel>}
      {data && data.result.comparison.length > 0 && <Panel title="Same-workload comparison">
        <div className="table-scroll"><table className="result-table"><thead><tr>
          <th>Policy</th>{paging ? <><th>Hits</th><th>Faults</th></> : <><th>Failed requests</th><th>External frag.</th><th>Largest span</th></>}<th>Engine ms</th>
        </tr></thead><tbody>{data.result.comparison.map(row => <tr key={row.policy}>
          <th>{row.policy}</th>{paging ? <><td>{row.metrics.hits}</td><td>{row.metrics.faults}</td></> :
            <><td>{row.metrics.failures}</td><td>{row.metrics.external_fragmentation}</td><td>{row.metrics.largest_free}</td></>}
          <td>{formatTime(row.milliseconds)}</td>
        </tr>)}</tbody></table></div>
        {data.result.belady && <p className="muted module-note">Belady’s anomaly with FIFO: {data.result.belady.frames.map((n, i) =>
          n + ' frames → ' + data.result.belady!.faults[i] + ' faults').join(' · ')}</p>}
      </Panel>}
      {paging && data && <Panel title="Hit and fault timeline"><div className="chips">{data.steps.slice(1).map((item, index) => (
        <button type="button" key={item.t} className={'page-event ' + (item.event === 'PAGE_HIT' ? 'page-hit' : 'page-fault')}
          aria-current={replay.index === index + 1 ? 'step' : undefined} onClick={() => replay.seek(index + 1)}
          aria-label={'Page ' + item.state.page + (item.event === 'PAGE_HIT' ? ', hit' : ', fault')}>{item.state.page}</button>
      ))}</div></Panel>}
    </div>
  </div><ReplayBar replay={replay} /></>
}

export function Frames({ view }: { view: MemoryView }) {
  return <>
    <div className="frame-grid">{view.frames.map((page, slot) => <div className={'frame ' + (slot === view.slot ? 'frame-active' : '')} key={slot}>
      <span>Frame {slot}</span><strong>{page ?? 'Empty'}</strong>
    </div>)}</div>
    {view.victim !== null && <p className="module-note">Evicted page <strong>{view.victim}</strong></p>}
    {view.order.length > 0 && <div className="module-note"><span className="muted">Replacement order snapshot</span>
      <div className="chips">{view.order.map(page => <span className="pid-chip" key={page}>{page}</span>)}</div></div>}
  </>
}

function BlockMap({ blocks }: { blocks: Block[] }) {
  return <><div className="block-map" aria-label="Memory blocks">
    {blocks.map(b => <div className={'block ' + (b.pid === null ? 'block-free' : '')} key={b.address}
      style={{ flexGrow: b.size, color: b.pid === null ? undefined : processColor(b.pid) }}
      title={(b.pid === null ? 'Free' : 'P' + b.pid) + ' · address ' + b.address + ' · ' + b.size + ' units'}>
      <strong>{b.pid === null ? 'Free' : 'P' + b.pid}</strong><small>{b.size}</small>
    </div>)}
  </div>
    <div className="table-scroll"><table className="result-table"><thead><tr><th>Address</th><th>Owner</th><th>Block size</th><th>Requested</th></tr></thead>
      <tbody>{blocks.map(b => <tr key={b.address}><td>{b.address}</td><td>{b.pid === null ? 'Free' : <PidChip pid={b.pid} />}</td>
        <td>{b.size}</td><td>{b.pid === null ? '—' : b.requested}</td></tr>)}</tbody></table></div></>
}

function BuddyTree({ view }: { view: MemoryView }) {
  const { blocks } = view
  const leaves = new Map(blocks.map(block => [block.node, block]))
  function node(id: number, size: number) {
    const block = leaves.get(id)
    return <li><span className="tree-node">{size} · {block ? block.pid === null ? 'Free' : 'P' + block.pid : 'Split'}</span>
      {!block && size > 1 && <ul>{node(id * 2, size / 2)}{node(id * 2 + 1, size / 2)}</ul>}</li>
  }
  const orders = view.free_orders.filter(order => order.addresses.length > 0).reverse()
  return <><div className="tree-scroll"><ul className="buddy-tree">{node(1, view.metrics.total)}</ul></div>
    {orders.length ? <div className="table-scroll"><table className="result-table"><thead><tr><th>Free block size</th><th>Addresses in list order</th></tr></thead>
      <tbody>{orders.map(({ size, addresses }) => <tr key={size}><td>{size}</td><td>{addresses.join(', ')}</td></tr>)}</tbody></table></div>
      : <p className="muted">No free blocks.</p>}</>
}
