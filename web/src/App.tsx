import { lazy, Suspense, useCallback, useEffect, useRef, useState, type FormEvent } from 'react'
import {
  Activity, Boxes, ChevronDown, ChevronLeft, ChevronRight, CircuitBoard, Cpu, Database,
  GitBranch, Layers, List, Moon, Pause, Play, Plus, RotateCcw, Sun, Trash2, TriangleAlert,
} from 'lucide-react'
import {
  algorithms, initialConfig, parseList, replayCursor, samples, simulate,
  type Algorithm, type Config, type Module, type ProcessInput, type ScriptEvent, type Simulation,
} from './simulation'
import { Metrics, PidChip, ProcessTable, Queues, Timeline } from './Visuals'
import { ResourceWorkbench, type ResourceModule } from './resources/ResourceWorkbench'

const StateDiagram = lazy(() => import('./StateDiagram'))
const TimingChart = lazy(() => import('./TimingChart'))

type SampleKey = keyof typeof samples
type Draft = Omit<ProcessInput, 'bursts'> & { key: number; bursts: string }
const toDrafts = (processes: ProcessInput[]): Draft[] => processes.map((p, key) => ({
  ...p, key, bursts: p.bursts.join(', '),
}))
const navItems = [
  { id: 'scheduling', label: 'CPU Scheduling', icon: Cpu },
  { id: 'process', label: 'Process Management', icon: GitBranch },
  { id: 'memory', label: 'Memory', icon: Database },
  { id: 'deadlock', label: 'Deadlock', icon: CircuitBoard },
  { id: 'performance', label: 'Performance & DSA', icon: Activity },
] as const

function workloads(rows: Draft[], config: Config): ProcessInput[] {
  const used = new Set<number>()
  return rows.map(row => {
    const bursts = parseList(row.bursts, 0, 31)
    if (!bursts || bursts.length % 2 === 0) {
      throw new Error('P' + row.pid + ' needs an odd list of non-negative CPU and I/O bursts.')
    }
    if (![row.pid, row.arrival, row.priority, row.class].every(Number.isInteger) || row.pid < 0 ||
        row.pid > 2147483647 || row.arrival < 0 || row.arrival > 10000 ||
        Math.abs(row.priority) > 2147483647 || row.class < 0 ||
        row.class >= (config.algorithm === 'MLQ' ? config.queues.length : 8)) {
      throw new Error('Check the PID, arrival, priority, and queue class for P' + row.pid + '.')
    }
    if (used.has(row.pid)) throw new Error('Each process needs a unique PID.')
    used.add(row.pid)
    return { pid: row.pid, arrival: row.arrival, priority: row.priority, class: row.class, bursts }
  })
}

function App() {
  const [module, setModule] = useState<Module>('scheduling')
  const [resourceModule, setResourceModule] = useState<ResourceModule | null>(null)
  const [sampleKey, setSampleKey] = useState<SampleKey>('staggered')
  const [config, setConfig] = useState<Config>(initialConfig)
  const [quanta, setQuanta] = useState('2, 4, 8')
  const [rows, setRows] = useState(() => toDrafts(samples.staggered.processes))
  const [events, setEvents] = useState<ScriptEvent[]>([])
  const [data, setData] = useState<Simulation | null>(null)
  const [index, setIndex] = useState(0)
  const [playing, setPlaying] = useState(false)
  const [speed, setSpeed] = useState(1)
  const [error, setError] = useState('')
  const [busy, setBusy] = useState(false)
  const [edited, setEdited] = useState(false)
  const [selected, setSelected] = useState<number | null>(null)
  const [light, setLight] = useState(() => localStorage.getItem('osim-theme') === 'light')
  const [action, setAction] = useState<ScriptEvent['action']>('CREATE')
  const [eventPid, setEventPid] = useState(5)
  const [eventPriority, setEventPriority] = useState(0)
  const [eventBursts, setEventBursts] = useState('3')
  const [showChart, setShowChart] = useState(false)
  const pending = useRef<AbortController | null>(null)
  const inputForm = useRef<HTMLFormElement>(null)

  const execute = useCallback(async (
    nextModule: Module, nextConfig: Config, processes: ProcessInput[], script: ScriptEvent[],
    mode: 'preview' | 'play' | number,
  ) => {
    pending.current?.abort()
    const controller = new AbortController()
    pending.current = controller
    setBusy(true)
    setPlaying(false)
    setError('')
    try {
      const result = await simulate(nextModule, nextConfig, processes, script, controller.signal)
      if (controller.signal.aborted) return
      const firstDispatch = result.steps.findIndex(step => step.event === 'DISPATCH')
      const position = mode === 'preview' ? Math.max(firstDispatch, 0)
        : typeof mode === 'number' ? Math.max(replayCursor(result.steps, mode), 0) : 0
      setData(result)
      setIndex(position)
      setEvents(script)
      setEdited(false)
      setPlaying(mode === 'play' && result.steps.length > 1)
      setSelected(result.steps[position]?.state.running ?? result.result.processes[0]?.pid ?? null)
    } catch (cause) {
      if (!controller.signal.aborted) setError(cause instanceof Error ? cause.message : 'Simulation failed.')
    } finally {
      if (!controller.signal.aborted) setBusy(false)
    }
  }, [])

  useEffect(() => {
    void execute('scheduling', initialConfig, samples.staggered.processes, [], 'preview')
    return () => pending.current?.abort()
  }, [execute])

  useEffect(() => {
    document.documentElement.dataset.theme = light ? 'light' : 'dark'
    localStorage.setItem('osim-theme', light ? 'light' : 'dark')
  }, [light])

  const steps = data?.steps ?? []
  const step = steps[index]
  const last = Math.max(0, steps.length - 1)
  useEffect(() => {
    if (!playing || resourceModule !== null || index >= last) return
    const timer = window.setTimeout(() => {
      setIndex(index + 1)
      if (index + 1 >= last) setPlaying(false)
    }, 460 / speed)
    return () => window.clearTimeout(timer)
  }, [playing, index, last, speed, resourceModule])

  function markEdited() {
    setEdited(true)
    setPlaying(false)
  }

  function choose(nextModule: Module, key: SampleKey) {
    const preset = samples[key]
    const nextConfig = { ...initialConfig, algorithm: preset.algorithm }
    setModule(nextModule)
    setSampleKey(key)
    setConfig(nextConfig)
    setQuanta('2, 4, 8')
    setRows(toDrafts(preset.processes))
    setData(null)
    setIndex(0)
    setEvents([])
    setSelected(null)
    setEventPid(Math.max(...preset.processes.map(p => p.pid)) + 1)
    setShowChart(false)
    void execute(nextModule, nextConfig, preset.processes, [], 'preview')
  }

  function changeConfig<K extends keyof Config>(key: K, value: Config[K]) {
    setConfig(current => ({ ...current, [key]: value }))
    markEdited()
  }

  function updateRow(key: number, change: Partial<Draft>) {
    setRows(current => current.map(row => row.key === key ? { ...row, ...change } : row))
    markEdited()
  }

  function addRow() {
    const ids = new Set(rows.map(row => row.pid))
    for (const event of events) if (event.action === 'CREATE') ids.add(event.process.pid)
    let pid = 1
    while (ids.has(pid)) pid++
    setRows([...rows, {
      key: Math.max(-1, ...rows.map(row => row.key)) + 1,
      pid, arrival: 0, priority: 0, class: 0, bursts: '3',
    }])
    markEdited()
  }

  function run(script: ScriptEvent[], mode: 'play' | number) {
    if (!inputForm.current?.reportValidity()) return
    try {
      const values = config.algorithm === 'MLFQ' ? parseList(quanta, 1, 8) : config.quanta
      if (!values) throw new Error('Enter one to eight positive feedback queue quanta.')
      const nextConfig = { ...config, quanta: values }
      void execute(module, nextConfig, workloads(rows, nextConfig), script, mode)
    } catch (cause) {
      setError(cause instanceof Error ? cause.message : 'Check the workload inputs.')
    }
  }

  function seek(position: number) {
    setPlaying(false)
    setIndex(Math.max(0, Math.min(last, position)))
  }

  function scriptAction(event: FormEvent) {
    event.preventDefault()
    if (!step) return
    let entry: ScriptEvent
    if (action === 'CREATE') {
      const bursts = parseList(eventBursts, 0, 31)
      if (!bursts || bursts.length % 2 === 0) {
        setError('Enter an odd list of CPU and I/O bursts for the new process.')
        return
      }
      entry = { t: step.t, action, process: { pid: eventPid, bursts, priority: eventPriority, class: 0 } }
    } else if (action === 'SET_PRIORITY') {
      entry = { t: step.t, action, pid: eventPid, priority: eventPriority }
    } else {
      entry = { t: step.t, action, pid: eventPid }
    }
    run([...events, entry], step.t)
  }

  const title = module === 'scheduling' ? 'CPU Scheduling' : 'Process Management'
  const pcb = step?.state.processes.find(p => p.pid === selected)
  const metrics = data?.metrics
  return <div className="app-shell">
    <aside className="sidebar">
      <div className="brand"><div className="brand-icon"><Layers size={22} /></div>
        <div><strong>OSim<span>.</span></strong><small>Systems workbench</small></div>
      </div>
      <nav aria-label="Simulator modules">
        <p className="nav-label">Modules</p>
        {navItems.map(({ id, label, icon: Icon }) => {
          const active = (resourceModule ?? module) === id
          return <button key={id} className={'nav-item ' + (active ? 'nav-active' : '')}
            type="button" aria-current={active ? 'page' : undefined}
            onClick={() => {
              setPlaying(false)
              if (id === 'scheduling' || id === 'process') {
                setResourceModule(null)
                if (id !== module) choose(id, id === 'process' ? 'io' : 'staggered')
              } else {
                setResourceModule(id)
              }
            }}>
            <Icon size={17} /><span>{label}</span>
          </button>
        })}
      </nav>
      <div className="sidebar-footer">
        <span><i /> Local simulation</span>
        <button className="icon-button" type="button" title={light ? 'Use dark theme' : 'Use light theme'}
          aria-label={light ? 'Use dark theme' : 'Use light theme'} onClick={() => setLight(!light)}>
          {light ? <Moon size={18} /> : <Sun size={18} />}
        </button>
      </div>
    </aside>

    <main className="workspace">
      {resourceModule ? <ResourceWorkbench key={resourceModule} module={resourceModule} /> : <>
      <header className="page-header">
        <div className="breadcrumb"><Boxes size={15} /> Simulator <span>/</span> {title}</div>
        <div className="page-intro"><div><h1>{title}</h1>
          <p>{module === 'scheduling'
            ? 'Configure a workload and replay how the CPU schedules each process.'
            : 'Follow process states, inspect PCBs, and insert actions into the replay.'}</p></div>
          <label className="sample-select"><span>Sample workload</span><div className="select-wrap">
            <select value={sampleKey} onChange={e => choose(module, e.target.value as SampleKey)}>
              {Object.entries(samples).map(([key, sample]) => <option key={key} value={key}>{sample.label}</option>)}
            </select><ChevronDown size={15} /></div></label>
        </div>
      </header>

      <div className="workbench">
        <form ref={inputForm} id="workload" className="panel settings" onSubmit={e => { e.preventDefault(); run(events, 'play') }}>
          <div className="panel-top"><div className="panel-icon"><List size={17} /></div><h2>Workload</h2></div>
          <div className="settings-body">
            <label className="field"><span>Scheduling policy</span><div className="select-wrap">
              <select value={config.algorithm} onChange={e => changeConfig('algorithm', e.target.value as Algorithm)}>
                {Object.entries(algorithms).map(([key, label]) => <option key={key} value={key}>{label}</option>)}
              </select><ChevronDown size={15} /></div></label>
            <div className="field-row">
              <label className="field"><span>Switch cost</span><input type="number" min={0} max={10000} required
                value={config.context_switch_cost} onChange={e => changeConfig('context_switch_cost', Number(e.target.value))} /></label>
              {config.algorithm === 'RR' && <label className="field"><span>Quantum</span><input type="number"
                min={1} max={10000} required value={config.quantum}
                onChange={e => changeConfig('quantum', Number(e.target.value))} /></label>}
            </div>
            {config.algorithm === 'PRIORITY' && <label className="check"><input type="checkbox" checked={config.preemptive}
              onChange={e => changeConfig('preemptive', e.target.checked)} />Preemptive</label>}
            {(config.algorithm === 'PRIORITY' || config.algorithm === 'MLQ') &&
              <label className="check"><input type="checkbox" checked={config.lower_is_higher}
                onChange={e => changeConfig('lower_is_higher', e.target.checked)} />Lower number has higher priority</label>}
            {config.algorithm === 'MLFQ' && <div className="field-row">
              <label className="field"><span>Level quanta</span><input value={quanta}
                onChange={e => { setQuanta(e.target.value); markEdited() }} /></label>
              <label className="field"><span>Boost interval</span><input type="number" min={0} max={10000} required
                value={config.boost_interval} onChange={e => changeConfig('boost_interval', Number(e.target.value))} /></label>
            </div>}
            {config.algorithm === 'MLQ' && <fieldset className="policy-list"><legend>Queue policies</legend>
              {config.queues.map((queue, level) => <div className="field-row" key={level}>
                <label className="field"><span>Level {level}</span><div className="select-wrap">
                  <select value={queue.algorithm} onChange={e => changeConfig('queues', config.queues.map((entry, i) =>
                    i === level ? { ...entry, algorithm: e.target.value as typeof queue.algorithm } : entry))}>
                    {(['FCFS', 'RR', 'SJF', 'PRIORITY'] as const).map(kind => <option key={kind}>{kind}</option>)}
                  </select><ChevronDown size={14} /></div></label>
                {queue.algorithm === 'RR' && <label className="field"><span>Quantum</span><input type="number"
                  min={1} max={10000} required value={queue.quantum} onChange={e => changeConfig('queues',
                    config.queues.map((entry, i) => i === level ? { ...entry, quantum: Number(e.target.value) } : entry))} /></label>}
              </div>)}
              <div className="queue-buttons">
                <button type="button" className="subtle" disabled={config.queues.length >= 8}
                  onClick={() => changeConfig('queues', [...config.queues, { algorithm: 'FCFS', quantum: 2 }])}>Add level</button>
                <button type="button" className="subtle" disabled={config.queues.length <= 1}
                  onClick={() => changeConfig('queues', config.queues.slice(0, -1))}>Remove last</button>
              </div>
            </fieldset>}
            <div className="process-heading"><h3>Processes <span>{rows.length}</span></h3>
              <button type="button" className="add-button" disabled={rows.length >= 64} onClick={addRow}><Plus size={15} /> Add</button></div>
            <div className="table-scroll"><table className="editor">
              <thead><tr><th>PID</th><th>Arrival</th><th>Bursts</th>
                {(config.algorithm === 'PRIORITY' || config.algorithm === 'MLQ') && <th>Priority</th>}
                {config.algorithm === 'MLQ' && <th>Class</th>}
                <th aria-label="Remove" /></tr></thead>
              <tbody>{rows.map(row => <tr key={row.key}>
                <td><input aria-label={'PID for process ' + row.pid} className="pid-input" type="number" min={0} max={2147483647} required
                  value={row.pid} onChange={e => updateRow(row.key, { pid: Number(e.target.value) })} /></td>
                <td><input aria-label={'Arrival for P' + row.pid} type="number" min={0} max={10000} required
                  value={row.arrival} onChange={e => updateRow(row.key, { arrival: Number(e.target.value) })} /></td>
                <td><input aria-label={'Bursts for P' + row.pid} required value={row.bursts}
                  onChange={e => updateRow(row.key, { bursts: e.target.value })} /></td>
                {(config.algorithm === 'PRIORITY' || config.algorithm === 'MLQ') &&
                  <td><input aria-label={'Priority for P' + row.pid} type="number" required value={row.priority}
                    onChange={e => updateRow(row.key, { priority: Number(e.target.value) })} /></td>}
                {config.algorithm === 'MLQ' && <td><input aria-label={'Class for P' + row.pid} type="number"
                  min={0} max={config.queues.length - 1} required value={row.class}
                  onChange={e => updateRow(row.key, { class: Number(e.target.value) })} /></td>}
                <td><button className="icon-button delete" aria-label={'Remove P' + row.pid} type="button"
                  onClick={() => { setRows(rows.filter(p => p.key !== row.key)); markEdited() }}><Trash2 size={15} /></button></td>
              </tr>)}</tbody>
            </table></div>
            {rows.length === 0 && <p className="muted">Add a process or choose a sample.</p>}
            <p className="field-note">Enter bursts as CPU, I/O, CPU (for example, 2, 4, 2).</p>
            <button className="primary run-button" type="submit" disabled={busy}><Play size={16} fill="currentColor" />
              {busy ? 'Running engine…' : 'Run simulation'}</button>
            {edited && <p className="field-note">Run again to apply your changes.</p>}
          </div>
        </form>

        <div className="results" aria-busy={busy}>
          {error && <div className="error" role="alert"><TriangleAlert size={18} /><span>{error}</span></div>}
          <Metrics data={data} />
          <section className="panel">
            <div className="panel-top"><div className="panel-icon"><Activity size={17} /></div><h2>CPU Timeline</h2>
              <span className="panel-meta">{data?.result.algorithm ?? '—'}</span></div>
            <div className="panel-body">
              <Timeline data={data} step={step} />
              <div className="event-strip"><span className="event-name">{step?.event.replaceAll('_', ' ') ?? 'REPLAY'}</span>
                <span>{step?.description ?? (busy ? 'Waiting for the engine.' : 'Run a simulation to capture a trace.')}</span>
                {step?.state.pid !== undefined && <PidChip pid={step.state.pid} />}
              </div>
            </div>
          </section>
          <section className="panel">
            <div className="panel-top"><div className="panel-icon"><Layers size={17} /></div><h2>Live Queues</h2>
              <span className="panel-meta">{step ? 'Tick ' + step.t : '—'}</span></div>
            <div className="panel-body"><Queues step={step} /></div>
          </section>
          {module === 'process' && <section className="panel">
            <div className="panel-top"><div className="panel-icon"><GitBranch size={17} /></div><h2>State Transitions</h2></div>
            <Suspense fallback={<div className="state-diagram empty">Loading diagram…</div>}>
              <StateDiagram step={step} previous={steps[index - 1]} />
            </Suspense>
          </section>}
          <section className="panel">
            <div className="panel-top"><div className="panel-icon"><Cpu size={17} /></div><h2>Process Snapshot</h2>
              <button type="button" className="subtle panel-action" aria-pressed={showChart}
                onClick={() => setShowChart(value => !value)}>{showChart ? 'Show snapshot' : 'Show final timings'}</button></div>
            {showChart ? <Suspense fallback={<div className="empty">Loading timings…</div>}>
              <TimingChart data={data} />
            </Suspense> :
              <ProcessTable processes={step?.state.processes ?? []} selected={selected} onSelect={setSelected} />}
            {module === 'process' && pcb && !showChart && <div className="pcb">
              <h3>PCB · <PidChip pid={pcb.pid} /></h3>
              <dl>{Object.entries({
                Arrival: pcb.arrival, Priority: pcb.priority, 'Burst index': pcb.burst_index,
                Remaining: pcb.remaining, 'CPU time': pcb.cpu_time, 'I/O time': pcb.io_time,
              }).map(([key, value]) => <div key={key}><dt>{key}</dt><dd>{value}</dd></div>)}</dl>
            </div>}
          </section>
          {module === 'process' && <section className="panel">
            <div className="panel-top"><div className="panel-icon"><Plus size={17} /></div><h2>Scripted Actions</h2>
              <span className="panel-meta">{step ? 'Tick ' + step.t : '—'}</span></div>
            <div className="panel-body">
              <form className="script-form" onSubmit={scriptAction}>
                <label className="field"><span>Action</span><div className="select-wrap">
                  <select value={action} onChange={e => setAction(e.target.value as ScriptEvent['action'])}>
                    <option value="CREATE">Create</option><option value="TERMINATE">Terminate</option>
                    <option value="SET_PRIORITY">Change priority</option>
                  </select><ChevronDown size={15} /></div></label>
                <label className="field"><span>PID</span><input type="number" min={0} max={2147483647} required
                  value={eventPid} onChange={e => setEventPid(Number(e.target.value))} /></label>
                {action === 'CREATE' && <label className="field"><span>Bursts</span><input required value={eventBursts}
                  onChange={e => setEventBursts(e.target.value)} /></label>}
                {action !== 'TERMINATE' && <label className="field"><span>Priority</span><input type="number" required
                  min={-2147483647} max={2147483647} value={eventPriority}
                  onChange={e => setEventPriority(Number(e.target.value))} /></label>}
                <button className="primary" type="submit" disabled={playing || busy || edited || !step || events.length >= 128}>Apply at tick</button>
              </form>
              {events.length > 0 && <ul className="script-list">{events.map((entry, i) => <li key={i}>
                <span>t={entry.t} · {entry.action.replaceAll('_', ' ')} · P{entry.action === 'CREATE' ? entry.process.pid : entry.pid}</span>
                <button className="icon-button delete" type="button" aria-label={'Remove script action ' + (i + 1)}
                  disabled={busy || playing} onClick={() => run(events.filter((_, j) => i !== j), step?.t ?? 0)}><Trash2 size={15} /></button>
              </li>)}</ul>}
            </div>
          </section>}
          {metrics && <div className="run-meta">Full run · {metrics.context_switches} context switches · {metrics.preemptions} preemptions
            · {metrics.completed} completed · {metrics.throughput.toFixed(2)} processes/tick</div>}
        </div>
      </div>
      <section className="replay" aria-label="Simulation replay controls">
        <div className="replay-buttons">
          <button type="button" className="icon-button" title="Reset" aria-label="Reset" onClick={() => seek(0)}
            disabled={!steps.length}><RotateCcw size={17} /></button>
          <button type="button" className="icon-button" title="Previous step" aria-label="Previous step"
            onClick={() => seek(index - 1)} disabled={index === 0}><ChevronLeft size={20} /></button>
          <button type="button" className="primary playback" disabled={busy || steps.length < 2}
            onClick={() => {
              if (playing) setPlaying(false)
              else { if (index === last) setIndex(0); setPlaying(true) }
            }}>{playing ? <Pause size={16} fill="currentColor" /> : <Play size={16} fill="currentColor" />}
            {playing ? 'Pause' : index > 0 && index < last ? 'Resume' : 'Play'}</button>
          <button type="button" className="icon-button" title="Next step" aria-label="Next step"
            onClick={() => seek(index + 1)} disabled={index >= last}><ChevronRight size={20} /></button>
        </div>
        <label className="scrubber"><span>Step <b>{steps.length ? index + 1 : 0}</b> / {steps.length}</span>
          <input type="range" min={0} max={last || 1} value={index} onChange={e => seek(Number(e.target.value))}
            disabled={last === 0} aria-label="Scrub simulation steps" /></label>
        <label className="speed"><span>{speed.toFixed(1)}×</span><input type="range" min={0.5} max={4} step={0.5}
          value={speed} onChange={e => setSpeed(Number(e.target.value))} aria-label="Playback speed" /></label>
      </section>
      </>}
    </main>
  </div>
}

export { App }
