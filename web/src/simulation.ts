export type Module = 'scheduling' | 'process'
export type Algorithm = 'FCFS' | 'SJF' | 'SRTF' | 'RR' | 'PRIORITY' | 'MLQ' | 'MLFQ'
export type ProcessState = 'NEW' | 'READY' | 'RUNNING' | 'WAITING' | 'TERMINATED'

export interface ProcessInput {
  pid: number
  arrival: number
  priority: number
  class: number
  bursts: number[]
}

export interface Process extends ProcessInput {
  state: ProcessState
  burst_index: number
  remaining: number
  level: number
  waiting: number
  turnaround: number | null
  response: number | null
  cpu_time: number
  io_time: number
}

export type ScriptEvent =
  | { t: number; action: 'CREATE'; process: Omit<ProcessInput, 'arrival'> }
  | { t: number; action: 'TERMINATE'; pid: number }
  | { t: number; action: 'SET_PRIORITY'; pid: number; priority: number }

export interface Segment {
  kind: 'PROCESS' | 'CS' | 'IDLE'
  pid?: number
  start: number
  end: number
}

interface Queue {
  level: number
  algorithm: Algorithm
  items: number[]
  head?: number
  tail?: number
  capacity?: number
  heap?: { pid: number; key: number; arrival: number }[]
}

export interface Step {
  t: number
  event: string
  description: string
  state: {
    pid?: number
    running: number | null
    ready: number[]
    waiting: number[]
    terminated: number[]
    processes: Process[]
    queues: Queue[]
  }
}

export interface Simulation {
  ok: true
  result: { algorithm: Algorithm; processes: Process[]; gantt: Segment[] }
  metrics: {
    makespan: number
    busy_time: number
    idle_time: number
    context_switch_time: number
    context_switches: number
    preemptions: number
    average_waiting: number
    average_turnaround: number
    average_response: number
    cpu_utilization: number
    throughput: number
    completed: number
    terminated: number
  }
  steps: Step[]
}

export interface Config {
  algorithm: Algorithm
  quantum: number
  context_switch_cost: number
  preemptive: boolean
  lower_is_higher: boolean
  quanta: number[]
  boost_interval: number
  queues: { algorithm: 'FCFS' | 'RR' | 'SJF' | 'PRIORITY'; quantum: number }[]
}

export const initialConfig: Config = {
  algorithm: 'SRTF', quantum: 2, context_switch_cost: 0, preemptive: false,
  lower_is_higher: true, quanta: [2, 4, 8], boost_interval: 0,
  queues: [{ algorithm: 'RR', quantum: 2 }, { algorithm: 'FCFS', quantum: 2 }],
}

export const algorithms: Record<Algorithm, string> = {
  FCFS: 'First Come, First Served',
  SJF: 'Shortest Job First',
  SRTF: 'Shortest Remaining Time First',
  RR: 'Round Robin',
  PRIORITY: 'Priority Scheduling',
  MLQ: 'Multilevel Queue',
  MLFQ: 'Multilevel Feedback Queue',
}

type Row = [pid: number, arrival: number, bursts: number[], priority: number, queue: number]
function workload(rows: Row[]): ProcessInput[] {
  return rows.map(([pid, arrival, bursts, priority, queue]) => ({
    pid, arrival, bursts, priority, class: queue,
  }))
}

export const samples = {
  staggered: {
    label: 'Staggered arrivals',
    algorithm: 'SRTF' as const,
    processes: workload([[1, 0, [8], 2, 1], [2, 1, [4], 1, 0], [3, 2, [2], 3, 0], [4, 4, [5], 2, 1]]),
  },
  io: {
    label: 'I/O blocking',
    algorithm: 'FCFS' as const,
    processes: workload([[1, 0, [2, 4, 2], 1, 0], [2, 0, [4], 2, 1], [3, 2, [1, 2, 2], 3, 0]]),
  },
  feedback: {
    label: 'Feedback queues',
    algorithm: 'MLFQ' as const,
    processes: workload([[1, 0, [10], 2, 1], [2, 1, [3], 1, 0], [3, 3, [4, 2, 1], 3, 0]]),
  },
}

export function parseList(raw: string, min: number, maxCount: number): number[] | null {
  const entries = raw.split(',').map(value => value.trim())
  if (entries.length > maxCount || entries.some(value => !/^\d+$/.test(value))) return null
  const values = entries.map(Number)
  return values.every(value => Number.isInteger(value) && value >= min && value <= 10000) ? values : null
}

export function replayCursor(steps: Pick<Step, 't'>[], time: number): number {
  const next = steps.findIndex(step => step.t > time)
  return next < 0 ? steps.length - 1 : Math.max(0, next - 1)
}

export async function simulate(
  module: Module, config: Config, processes: ProcessInput[], events: ScriptEvent[], signal: AbortSignal,
): Promise<Simulation> {
  const response = await fetch('/api/' + module + '/simulate', {
    method: 'POST', headers: { 'Content-Type': 'application/json' }, signal,
    body: JSON.stringify({ config, input: { processes, events } }),
  })
  const body = await response.json().catch(() => null)
  if (!response.ok || !body?.ok) {
    throw new Error(body?.error?.message ?? 'The local API did not respond. Check that it is running on port 8000.')
  }
  return body
}
