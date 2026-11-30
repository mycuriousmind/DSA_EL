import { Background, MarkerType, ReactFlow, type Edge, type Node } from '@xyflow/react'
import '@xyflow/react/dist/style.css'
import type { ProcessState, Step } from './simulation'

const positions: Record<ProcessState, [number, number]> = {
  NEW: [0, 0], READY: [170, 0], RUNNING: [340, 0], WAITING: [170, 115], TERMINATED: [340, 115],
}
const paths: [ProcessState, ProcessState][] = [
  ['NEW', 'READY'], ['READY', 'RUNNING'], ['RUNNING', 'READY'], ['RUNNING', 'WAITING'],
  ['WAITING', 'READY'], ['RUNNING', 'TERMINATED'], ['READY', 'TERMINATED'], ['WAITING', 'TERMINATED'],
]
const transitions: Record<string, ProcessState> = {
  PROCESS_ARRIVE: 'NEW', DISPATCH: 'READY', PREEMPT: 'RUNNING', IO_REQUEST: 'RUNNING', IO_COMPLETE: 'WAITING',
}

export default function StateDiagram({ step, previous }: { step?: Step; previous?: Step }) {
  const pid = step?.state.pid
  const process = step?.state.processes.find(p => p.pid === pid)
  const from = step && (transitions[step.event] ??
    (step.event === 'TERMINATE' ? previous?.state.processes.find(p => p.pid === pid)?.state : undefined))
  const nodes: Node[] = (Object.keys(positions) as ProcessState[]).map(id => ({
    id, data: { label: id.toLowerCase() },
    position: { x: positions[id][0], y: positions[id][1] },
    className: process?.state === id ? 'flow-active' : 'flow-node',
  }))
  const edges: Edge[] = paths.map(([source, target]) => {
    const active = from === source && process?.state === target
    const color = active ? 'var(--accent)' : 'var(--flow-edge)'
    return {
      id: source + target, source, target, animated: active,
      markerEnd: { type: MarkerType.ArrowClosed, color },
      style: { stroke: color, strokeWidth: active ? 3 : 1.4 },
    }
  })
  return <div className="state-diagram" aria-label="Process state transition diagram">
    <ReactFlow nodes={nodes} edges={edges} fitView fitViewOptions={{ padding: 0.16 }}
      nodesDraggable={false} nodesConnectable={false} elementsSelectable={false}
      zoomOnScroll={false} panOnDrag={false} preventScrolling={false}>
      <Background gap={18} size={1} color="var(--line)" />
    </ReactFlow>
  </div>
}
