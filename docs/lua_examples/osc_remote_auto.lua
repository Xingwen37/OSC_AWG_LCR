-- Remote AUTO over WiFi: pure OSC path test (MCU -> FPGA -> AD9288).
-- Signal source is external to this script; nothing on the AWG/DAC8562
-- side is touched. Avoid string.format('%d') (newlib-nano %lld gap).
print('OSC remote AUTO start')

local r = osc.auto('ch1')
print('auto.submit', r.ok, r.seq, r.error or r.result or '')
if not r.ok then
  error('osc.auto submit failed')
end

local st = osc.wait(r.seq, 15000)
print('auto.wait', st.state, st.result, st.backend_code)

for _, ch in ipairs({ 'ch1', 'ch2' }) do
  local freq = osc.measure(ch, 'freq')
  local vpp = osc.measure(ch, 'vpp')
  local vmin = osc.measure(ch, 'min')
  local vmax = osc.measure(ch, 'max')
  print('measure ' .. ch ..
        ' freq=' .. tostring(freq.value) ..
        ' vpp=' .. tostring(vpp.value) ..
        ' min=' .. tostring(vmin.value) ..
        ' max=' .. tostring(vmax.value))
end

local run = osc.run(true)
if run.ok then
  local rst = osc.wait(run.seq, 3000)
  print('run.wait', rst.state)
end

print('OSC remote AUTO done')
