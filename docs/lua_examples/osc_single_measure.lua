print('OSC single measurement demo start')

local function submit(label, result)
  print(label, result.ok, result.seq, result.error or result.result or '')
  if not result.ok then
    error(label .. ' submit failed: ' .. tostring(result.error or result.result))
  end
  local status = osc.wait(result.seq, 1500)
  print(label .. '.wait', status.state, status.result, status.backend_code)
  return status
end

local cfg = osc.configure({
  time_scale = 0.00001,
  trigger_mode = 'auto',
  trigger_source = 'ch1',
  trigger_slope = 'rising',
  ch1 = {
    enabled = true,
    waveform = true,
    vscale = 1.0,
    voffset = 0.0,
    coupling = 'dc',
    probe = 1,
    trigger_level = 0.0,
  },
})

for i, item in ipairs(cfg) do
  print('cfg', i, item.name, item.ok, item.seq)
end

submit('osc.single', osc.single())

for _, name in ipairs({ 'freq', 'vpp', 'avg', 'duty' }) do
  local m = osc.measure('ch1', name)
  print('measure', name, m.ok, m.value)
end

print('OSC single measurement demo done')
