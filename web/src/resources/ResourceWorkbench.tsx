import { lazy, Suspense } from 'react'
import { Boxes } from 'lucide-react'

const Memory = lazy(() => import('./Memory').then(m => ({ default: m.MemoryDashboard })))
const Deadlock = lazy(() => import('./Deadlock').then(m => ({ default: m.DeadlockDashboard })))
const Performance = lazy(() => import('./Performance').then(m => ({ default: m.PerformanceDashboard })))

export type ResourceModule = 'memory' | 'deadlock' | 'performance'
const copy = {
  memory: ['Memory', 'Replay allocation, buddy splits, and page replacement on a shared workload.'],
  deadlock: ['Deadlock', 'Explore resource cycles, check safety, and replay recovery.'],
  performance: ['Performance & DSA', 'Compare engine results, measure data structure operations, and inspect live structures.'],
}

export function ResourceWorkbench({ module }: { module: ResourceModule }) {
  const [title, description] = copy[module]
  return <>
    <header className="page-header">
      <div className="breadcrumb"><Boxes size={15} /> Simulator <span>/</span> {title}</div>
      <div className="page-intro"><div><h1>{title}</h1><p>{description}</p></div></div>
    </header>
    <Suspense fallback={<div className="panel empty">Loading dashboard…</div>}>
      {module === 'memory' ? <Memory /> : module === 'deadlock' ? <Deadlock /> : <Performance />}
    </Suspense>
  </>
}
