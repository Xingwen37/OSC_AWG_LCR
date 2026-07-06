print('AWG CH1/CH2 50kHz 5Vpp sine start')

local function submit(label, result)
  print(label, result.ok, result.seq, result.error or result.result or '')
  if not result.ok then
    error(label .. ' failed: ' .. tostring(result.error or result.result))
  end
  local status = awg.wait(result.seq, 1000)
  print(label .. '.wait', status.state, status.result, status.backend_code)
  if status.state ~= 'acked' then
    error(label .. ' not acked: ' .. tostring(status.state))
  end
  return status
end

for _, ch in ipairs({ 'ch1', 'ch2' }) do
  submit(ch .. '.wave', awg.set_wave(ch, 'sine'))
  submit(ch .. '.freq', awg.set_freq(ch, 50000))
  submit(ch .. '.vpp', awg.set_vpp(ch, 5.0))
  submit(ch .. '.offset', awg.set_offset(ch, 0.0))
  submit(ch .. '.output', awg.output(ch, true))
end

print('AWG CH1/CH2 50kHz 5Vpp sine done')
