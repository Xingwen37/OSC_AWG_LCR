print('AWG configure both channels demo start')

local function configure(ch)
  local results = awg.configure(ch, {
    wave = 'sine',
    freq = 50000,
    vpp = 5.0,
    offset = 0.0,
    output = true,
  })
  for i, item in ipairs(results) do
    print(ch, i, item.name, item.ok, item.seq)
    if item.ok then
      local status = awg.wait(item.seq, 1000)
      print(ch, item.name .. '.wait', status.state, status.result, status.backend_code)
    end
  end
end

configure('ch1')
configure('ch2')

print('AWG configure both channels demo done')
