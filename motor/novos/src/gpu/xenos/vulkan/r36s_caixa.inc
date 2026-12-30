// SP_CAIXA=N (so no PC): a cada N quadros, anota em SP_DETALHE o retangulo que cada desenho ocupa na tela.
namespace {
struct R36sPonto : rex::gpu::ShaderInterpreter::ExportSink {
  float p[4] = {0, 0, 0, 1};
  float cor[4] = {0, 0, 0, 0};
  void Export(rex::xenos::ucode::ExportRegister r, const rex::f32* v, rex::u32 m) override {
    for (rex::u32 i = 0; i < 4; ++i) {
      if (!(m >> i & 1)) continue;
      if (r == rex::xenos::ucode::ExportRegister::kVSPosition) p[i] = v[i];
      if (rex::u32(r) == 0) cor[i] = v[i];
    }
  }
};
void R36sCaixa(FILE* d, const rex::xenos::RegisterFile& regs, rex::IPhysicalMemory& mem,
               const rex::gpu::Shader& vs, const rex::gpu::Shader* ps, rex::u32 menor, rex::u32 maior) {
  if (!rex::gpu::ShaderInterpreter::CanInterpretShader(vs) || maior < menor || maior - menor > 60000) return;
  rex::gpu::ShaderInterpreter in(regs, mem);
  in.SetShader(vs);
  float a = 1e9f, b = 1e9f, c = -1e9f, e = -1e9f;
  R36sPonto s;
  in.SetExportSink(&s);
  for (rex::u32 i = menor; i <= maior; ++i) {
    in.GetTempRegisters()[0] = float(i);
    in.Execute();
    const float w = (regs[0x2206] >> 8 & 1) ? 1.0f : s.p[3];
    const float x = s.p[0] / w, y = s.p[1] / w;
    a = std::min(a, x), c = std::max(c, x), b = std::min(b, y), e = std::max(e, y);
  }
  rex::u32 vf = 0, base = 0, tam = 0;
  for (rex::u32 w = 0; w < 3; ++w) {
    if (const rex::u32 bits = vs.GetConstantRegisterMap().vertex_fetch_bitmap[w]) {
      vf = w * 32 + std::countr_zero(bits);
      const auto q = regs.GetVertexFetch(vf);
      base = rex::u32(q.address) << 2, tam = rex::u32(q.size) * 4;
      break;
    }
  }
  std::fprintf(d, "B %.3f %.3f %.3f %.3f vp %g %g %g %g mist %08x est %08x%08x vb %08x+%u i0 %g %g %g %g jan %08x %08x", a, b, c, e,
               std::bit_cast<float>(rex::u32(regs[0x210F])), std::bit_cast<float>(rex::u32(regs[0x2110])),
               std::bit_cast<float>(rex::u32(regs[0x2111])), std::bit_cast<float>(rex::u32(regs[0x2112])),
               rex::u32(regs[0x2201]), rex::u32(regs[0x210D]), rex::u32(regs[0x210C]), base, tam, s.cor[0], s.cor[1], s.cor[2], s.cor[3],
               rex::u32(regs[0x2081]), rex::u32(regs[0x2082]));
  if (ps) {
    for (const auto& q : ps->GetTextureBindings()) {
      const auto z = regs.GetTextureFetch(q.fetch_constant);
      std::fprintf(d, " t%u:%08x%08x%08x%08x%08x%08x", rex::u32(q.fetch_constant), rex::u32(z.dword_0), rex::u32(z.dword_1), rex::u32(z.dword_2), rex::u32(z.dword_3), rex::u32(z.dword_4), rex::u32(z.dword_5));
    }
  }
  std::fputs("\n", d);
}
}  // namespace