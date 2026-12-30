# Créditos

## Este porte

**JhowRob** ([jhowrob-cyber](https://github.com/jhowrob-cyber)): ideia, direção e todos os testes no aparelho.
**Claude** (IA da Anthropic): programação.

## Projetos que usamos

Sem eles este porte não existiria.

| Projeto | De quem | Para que serve aqui | Licença |
|---|---|---|---|
| [ReXGlue SDK 0.16.1](https://github.com/rexglue/rexglue-sdk) | Tom Clay | Traduz o jogo e faz o papel do Xbox 360 | BSD de 3 cláusulas |
| [Xenia](https://xenia.jp) | Ben Vanik e colaboradores | Base do ReXGlue, incluindo a parte de vídeo que modificamos | BSD de 3 cláusulas |
| [Roboto](https://github.com/googlefonts/roboto) | Google | Letras do nosso menu | Apache 2.0 |

A pasta `motor/` contém código do ReXGlue e do Xenia modificado por nós. O texto completo das licenças está em `licencas/`.

## O que o ReXGlue traz junto

Estas peças entram quando você compila. Não estão neste repositório, e cada uma segue a própria licença, que vem na pasta `licenses` do ReXGlue.

| Peça | De quem | Licença |
|---|---|---|
| CLI11 | University of Cincinnati, Henry Schreiner | BSD de 3 cláusulas |
| Dear ImGui | Omar Cornut | MIT |
| DirectX Shader Compiler | University of Illinois, Microsoft | NCSA |
| dxbc | Advanced Micro Devices | MIT |
| ExCrypt | emoose | BSD de 3 cláusulas |
| FFmpeg | Equipe do FFmpeg | LGPL 2.1 ou mais nova |
| FXAA | NVIDIA | BSD |
| glslang | Google, Khronos e outros | BSD de 3 cláusulas e outras |
| inja | Lars Berscheid | MIT |
| JSON for Modern C++ | Niels Lohmann | MIT |
| libmspack | Stuart Caie | LGPL 2.1 |
| ProggyFonts | Tristan Grimmer | MIT |
| RenderDoc (cabeçalho) | Baldur Karlsson | MIT |
| SDL3 | Sam Lantinga | zlib |
| SIMDe | Evan Nemerson | MIT |
| SMOL-V | Aras Pranckevičius | MIT ou domínio público |
| spdlog | Gabi Melman | MIT |
| stb | Sean Barrett | MIT ou domínio público |
| TLSF | Matthew Conte | BSD |
| toml++ | Mark Gillard | MIT |
| Tracy | Bartosz Taudul | BSD de 3 cláusulas |
| Vulkan Headers | Khronos Group | Apache 2.0 ou MIT |
| Vulkan Memory Allocator | Advanced Micro Devices | MIT |
| XenosRecomp | hedge-dev e colaboradores | MIT |
| xxHash | Yann Collet | BSD de 2 cláusulas |
| Zstandard | Meta | BSD |
| Desmontador do GNU binutils (só na ferramenta de PC) | Free Software Foundation | GPL 2 ou mais nova |

As bibliotecas do sistema (glibc, libstdc++, X11, Wayland e outras) vêm dos pacotes do Ubuntu 24.04, com as licenças deles.

## Inspiração

- Os ports da comunidade do R36S, que mostraram que o aparelho aguenta mais do que parece. O menu aberto com SELECT 3 vezes veio dessa ideia.
- A equipe do ArkOS.

## O jogo

*South Park: The Stick of Truth* foi feito pela Obsidian Entertainment com a South Park Digital Studios e publicado pela Ubisoft. Nada dele está neste repositório.

Faltou alguém? Abra uma *issue* que a gente corrige.
