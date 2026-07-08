-- SPI4 resilience stress: 20 rounds of OSC AUTO + full AWG parameter writes.
-- Run with the external generator feeding 50 kHz 5 Vpp into AD9288.
-- Avoid string.format('%d') (newlib-nano %lld gap); use tostring().
print('SPI4 stress start')

local auto_fail = 0
local awg_fail = 0

local function awg_step(label, fn, ...)
  local args = { ... }
  local r = fn(table.unpack(args))
  if not r.ok then
    awg_fail = awg_fail + 1
    print('awg submit fail ' .. label)
    return
  end
  local st = awg.wait(r.seq, 2000)
  if st.state ~= 'acked' then
    awg_fail = awg_fail + 1
    print('awg fail ' .. label .. ' state=' .. tostring(st.state) ..
          ' code=' .. tostring(st.backend_code))
  end
end

for round = 1, 20 do
  local r = osc.auto('ch1')
  if r.ok then
    local st = osc.wait(r.seq, 20000)
    if st.state ~= 'acked' then
      auto_fail = auto_fail + 1
      print('auto fail round ' .. tostring(round) ..
            ' state=' .. tostring(st.state) ..
            ' code=' .. tostring(st.backend_code))
    end
  else
    auto_fail = auto_fail + 1
    print('auto submit fail round ' .. tostring(round))
  end

  for _, ch in ipairs({ 'ch1', 'ch2' }) do
    awg_step(ch .. '.wave', awg.set_wave, ch, 'sine')
    awg_step(ch .. '.freq', awg.set_freq, ch, 50000)
    awg_step(ch .. '.vpp', awg.set_vpp, ch, 5.0)
    awg_step(ch .. '.offset', awg.set_offset, ch, 0.0)
    awg_step(ch .. '.output', awg.output, ch, true)
  end

  if (round % 5) == 0 then
    print('round ' .. tostring(round) .. ' done auto_fail=' ..
          tostring(auto_fail) .. ' awg_fail=' .. tostring(awg_fail))
  end
end

print('SPI4 stress done auto_fail=' .. tostring(auto_fail) ..
      ' awg_fail=' .. tostring(awg_fail))
