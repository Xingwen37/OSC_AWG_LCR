-- Remote AUTO demo: AWG CH1/CH2 drive 50 kHz 5 Vpp sine into AD9288,
-- then trigger the OSC AUTO routine and read back measurements.
-- NOTE: avoid string.format('%d') - Lua integer format hits the newlib-nano
-- %lld gap and prints literal "ld"; stick to print/tostring.
print('AWG 50kHz 5Vpp -> OSC AUTO start')

local function submit(mod, label, result, timeout_ms)
  print(label, result.ok, result.seq, result.error or result.result or '')
  if not result.ok then
    error(label .. ' submit failed: ' .. tostring(result.error or result.result))
  end
  local status = mod.wait(result.seq, timeout_ms or 2000)
  print(label .. '.wait', status.state, status.result, status.backend_code)
  if status.state ~= 'acked' then
    error(label .. ' not acked: ' .. tostring(status.state))
  end
  return status
end

-- 1. AWG: both channels 50 kHz / 5 Vpp / sine / no offset, outputs on.
for _, ch in ipairs({ 'ch1', 'ch2' }) do
  submit(awg, ch .. '.wave', awg.set_wave(ch, 'sine'))
  submit(awg, ch .. '.freq', awg.set_freq(ch, 50000))
  submit(awg, ch .. '.vpp', awg.set_vpp(ch, 5.0))
  submit(awg, ch .. '.offset', awg.set_offset(ch, 0.0))
  submit(awg, ch .. '.output', awg.output(ch, true))
end

mcu.sleep_ms(200)

-- 2. Remote AUTO (same routine as the front-panel AUTO button).
submit(osc, 'osc.auto', osc.auto('ch1'), 15000)

-- 3. Verify: measured freq/vpp on both channels.
for _, ch in ipairs({ 'ch1', 'ch2' }) do
  local freq = osc.measure(ch, 'freq')
  local vpp = osc.measure(ch, 'vpp')
  print('measure ' .. ch .. ' freq=' .. tostring(freq.value) .. ' vpp=' .. tostring(vpp.value))
end

-- 4. Leave the scope free-running so the display keeps updating.
submit(osc, 'osc.run', osc.run(true), 3000)

print('AWG 50kHz 5Vpp -> OSC AUTO done')
