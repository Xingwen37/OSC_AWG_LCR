local function submit(label, result)
  if not result then
    error(label .. " returned nil")
  end
  if not result.ok then
    error(label .. " failed: " .. tostring(result.result or result.error or "unknown"))
  end
  print(label, "seq", result.seq, "result", result.result or 0)
end

local function setup_channel(ch)
  submit(ch .. ".freq", awg.set_freq(ch, 25000))
  submit(ch .. ".vpp", awg.set_vpp(ch, 5.0))
  submit(ch .. ".offset", awg.set_offset(ch, 0.0))
  submit(ch .. ".wave", awg.set_wave(ch, "square"))
  submit(ch .. ".output", awg.output(ch, true))
end

print("AWG CH1/CH2 25kHz 5V square begin")
setup_channel("ch1")
setup_channel("ch2")
print("AWG CH1/CH2 25kHz 5V square done")
