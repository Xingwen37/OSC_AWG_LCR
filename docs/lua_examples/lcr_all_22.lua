print("LCR all numeric values 22 begin")

local written = lcr.write_result({
  primary = "r",
  primary_value = 22,
  q = 22,
  d = 22,
  esr = 22,
  z = 22,
  theta = 22,
})

if not written.ok then
  error("lcr.write_result failed")
end

print("lcr.result", written.primary, written.primary_value)

local readback = lcr.read()
print("lcr.read", readback.ok, readback.primary, readback.primary_value,
      readback.q, readback.d, readback.esr, readback.z, readback.theta)

print("LCR all numeric values 22 done")
