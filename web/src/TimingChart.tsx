import { Bar, BarChart, CartesianGrid, ResponsiveContainer, Tooltip, XAxis, YAxis } from 'recharts'
import { pidLabel } from './Visuals'
import type { Simulation } from './simulation'

export default function TimingChart({ data }: { data: Simulation | null }) {
  if (!data?.result.processes.length) return <div className="empty">Final timing metrics will appear here.</div>
  const values = data.result.processes.map(p => ({
    name: pidLabel(p.pid), Waiting: p.waiting, Turnaround: p.turnaround, Response: p.response,
  }))
  return <div className="timing-chart">
    <div className="legend chart-legend">
      <span><i style={{ background: '#54d6c7' }} />Waiting</span>
      <span><i style={{ background: '#ad9afa' }} />Turnaround</span>
      <span><i style={{ background: '#f0b66d' }} />Response</span>
    </div>
    <ResponsiveContainer width="100%" height={206} minWidth={0}>
      <BarChart data={values} margin={{ top: 12, right: 10, bottom: 0, left: -24 }}>
        <CartesianGrid vertical={false} stroke="var(--line)" strokeDasharray="3 4" />
        <XAxis dataKey="name" tickLine={false} axisLine={false} tick={{ fill: 'var(--muted)', fontSize: 12 }} />
        <YAxis allowDecimals={false} axisLine={false} tickLine={false} tick={{ fill: 'var(--muted)', fontSize: 12 }} />
        <Tooltip cursor={{ fill: 'var(--surface-2)' }} contentStyle={{ background: 'var(--surface)', border: '1px solid var(--line)', borderRadius: 10 }} />
        <Bar dataKey="Waiting" fill="#54d6c7" radius={[3, 3, 0, 0]} isAnimationActive={false} />
        <Bar dataKey="Turnaround" fill="#ad9afa" radius={[3, 3, 0, 0]} isAnimationActive={false} />
        <Bar dataKey="Response" fill="#f0b66d" radius={[3, 3, 0, 0]} isAnimationActive={false} />
      </BarChart>
    </ResponsiveContainer>
  </div>
}
