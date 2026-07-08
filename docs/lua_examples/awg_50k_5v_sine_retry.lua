-- AWG CH1/CH2 50 kHz 5 Vpp sine, with per-step retry to ride out the
-- intermittent SPI reject seen on the CH2 AD9708 writes after rewiring.
-- Avoid string.format('%d') (newlib-nano %lld gap).
print('AWG CH1/CH2 50kHz 5Vpp sine (retry) start')

local function submit(label, fn, ...)
  local args = { ... }
  for attempt = 1, 5 do
    local r = fn(table.unpack(args))
    if r.ok then
      local st = awg.wait(r.seq, 1500)
      if st.state == 'acked' then
        print(label, 'ok attempt=' .. tostring(attempt))
        return
      end
      print(label, 'retry attempt=' .. tostring(attempt) ..
            ' state=' .. tostring(st.state) ..
            ' code=' .. tostring(st.backend_code))
    else
      print(label, 'submit-retry attempt=' .. tostring(attempt) ..
            ' err=' .. tostring(r.error or r.result))
    end
    mcu.sleep_ms(50)
  end
  error(label .. ' failed after retries')
end

for _, ch in ipairs({ 'ch1', 'ch2' }) do
  submit(ch .. '.wave',   awg.set_wave,   ch, 'sine')
  submit(ch .. '.freq',   awg.set_freq,   ch, 50000)
  submit(ch .. '.vpp',    awg.set_vpp,    ch, 5.0)
  submit(ch .. '.offset', awg.set_offset, ch, 0.0)
  submit(ch .. '.output', awg.output,     ch, true)
end

print('AWG CH1/CH2 50kHz 5Vpp sine (retry) done')
