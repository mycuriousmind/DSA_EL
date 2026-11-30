import { describe, expect, it } from 'vitest'
import { parseList, replayCursor } from './simulation'

describe('workload controls', () => {
  it('reads comma-separated bursts including zero', () => {
    expect(parseList('2, 0, 4', 0, 31)).toEqual([2, 0, 4])
    expect(parseList('0', 1, 8)).toBeNull()
    expect(parseList('2,', 0, 31)).toBeNull()
    expect(parseList('2, 4', 1, 1)).toBeNull()
    expect(parseList('2.5', 0, 31)).toBeNull()
  })

  it('shows all same-tick actions when a script is replayed', () => {
    const steps = [0, 1, 1, 2, 4].map(t => ({ t }))
    expect(replayCursor(steps, 1)).toBe(2)
    expect(replayCursor(steps, 3)).toBe(3)
    expect(replayCursor(steps, 9)).toBe(4)
    expect(replayCursor([], 0)).toBe(-1)
  })
})
