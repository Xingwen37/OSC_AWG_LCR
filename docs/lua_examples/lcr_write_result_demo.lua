print('LCR write result demo start')

local written = lcr.write_result({
  primary = 'c',
  primary_value = 47000.0,
  q = 6.3,
  d = 0.15,
  esr = 12.0,
  z = 66.0,
  theta = -89.0,
})

print('written', written.ok, written.primary, written.primary_value, written.q, written.d)

local readback = lcr.read()
print('readback', readback.ok, readback.primary, readback.primary_value, readback.z, readback.theta)

print('LCR write result demo done')
