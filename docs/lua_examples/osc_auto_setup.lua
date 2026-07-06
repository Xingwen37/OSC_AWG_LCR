print('OSC auto setup demo start')

local result = osc.auto('ch1')
print('osc.auto', result.ok, result.seq, result.error or result.result or '')
if not result.ok then
  error('osc.auto submit failed')
end

local status = osc.wait(result.seq, 3000)
print('osc.auto.wait', status.state, status.result, status.backend_code)

local freq = osc.measure('ch1', 'freq')
local vpp = osc.measure('ch1', 'vpp')
print('auto.measure', freq.ok, freq.value, vpp.ok, vpp.value)

print('OSC auto setup demo done')
