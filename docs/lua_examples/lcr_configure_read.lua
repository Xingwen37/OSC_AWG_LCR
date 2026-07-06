print('LCR configure/read demo start')

local results = lcr.configure({
  primary = 'c',
  freq = 1000,
  level = 1.0,
  equiv = 'series',
  range = 'auto',
  condition = 'manual',
  enabled = true,
})

for i, item in ipairs(results) do
  print('cfg', i, item.name, item.ok, item.seq)
  if item.ok then
    local status = lcr.wait(item.seq, 1000)
    print('cfg.wait', item.name, status.state, status.result, status.backend_code)
  end
end

local value = lcr.read()
print('lcr.read', value.ok, value.primary, value.primary_value, value.test_freq, value.test_level)

print('LCR configure/read demo done')
