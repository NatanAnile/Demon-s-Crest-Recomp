-- Referência independente: sem apertar nada, a cada troca de cena espera 90 quadros e grava a foto e a WRAM.
-- O dc_teste --cenas faz o mesmo no recomp; recomp.py confere compara os dois.
-- Erro nenhum pode deixar a janela aberta: o corpo roda protegido, o motivo sai no console e o BizHawk fecha.
local ok, erro = pcall(function()
local pasta, limite = os.getenv("DC_PASTA"), tonumber(os.getenv("DC_QUADROS"))
local antes, falta, n = -1, 0, 0
local log = assert(io.open(pasta .. "/cenas.txt", "w"))
client.speedmode(6400)
for q = 1, limite do
  emu.frameadvance()
  local k = memory.read_u8(0x8D, "WRAM") * 256 + memory.read_u8(0xF9, "WRAM")
  if k ~= antes then antes = k; falta = 90 end
  if falta > 0 then
    falta = falta - 1
    if falta == 0 then
      n = n + 1
      log:write(string.format("%d %d %04X\n", n, q, k)); log:flush()
      client.screenshot(string.format("%s/%03d.png", pasta, n))
      local f = io.open(string.format("%s/%03d.ram", pasta, n), "wb")
      local b = memory.read_bytes_as_array(0, 0x20000, "WRAM")
      for i = 1, #b, 4096 do f:write(string.char(table.unpack(b, i, math.min(i + 4095, #b)))) end
      f:close()
    end
  end
end
log:close()
end)
if not ok then local f = io.open(os.getenv("DC_ERRO"), "w"); if f then f:write(tostring(erro), " | ", tostring(os.getenv("DC_PASTA"))); f:close() end; print("ERRO_CENAS " .. tostring(erro) .. " | pasta=" .. tostring(os.getenv("DC_PASTA"))) end
client.exit()
