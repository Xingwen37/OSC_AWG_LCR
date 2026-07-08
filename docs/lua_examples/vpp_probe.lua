-- Minimal probe: does the DAC8562 path (SPI2) respond at all?
local r = awg.set_vpp('ch1', 5.0)
print('vpp.submit', r.ok, r.seq, r.error or '')
if r.ok then
  local st = awg.wait(r.seq, 3000)
  print('vpp.wait', st.state, st.result, st.backend_code)
end
print('vpp probe done')
