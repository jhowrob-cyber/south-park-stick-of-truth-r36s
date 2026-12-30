# Montar no PC

**Leia primeiro:** estes são os passos que usamos no nosso PC com Windows, organizados para quem quiser repetir. **Ainda não foram testados do zero em outro computador.** Pode faltar algum detalhe. Se travar, abra uma *issue* com o erro.

Este documento é para quem já compilou programas antes.

**Atalho:** em [Releases](https://github.com/jhowrob-cyber/south-park-stick-of-truth-r36s/releases) há um pacote com a nossa parte já compilada. Com ele você pula os passos 3 e 4. O jogo (passo 2) cada um precisa compilar com a própria cópia.

## O que você precisa

- A sua cópia da versão de **Xbox 360** de *South Park: The Stick of Truth*, com os arquivos extraídos. É preciso ter o `default.xex` e o `xbox_data.oaf`. Os endereços usados aqui valem para a versão que testamos; outra região ou uma atualização pode não funcionar.
- [ReXGlue SDK **0.16.1**](https://github.com/rexglue/rexglue-sdk/releases/tag/v0.16.1), os dois pacotes: `win-amd64` (a ferramenta) e `linux-arm64` (as bibliotecas do aparelho).
- Clang/LLVM com LLD, CMake 3.25 ou mais novo, Ninja e Git. Usamos os do Visual Studio 2022 Build Tools.
- Python 3.14, só para converter vídeos.
- Bastante espaço livre e paciência: a primeira compilação demora.

## 1. Pasta do sistema do aparelho (sysroot)

Abra em uma mesma pasta estes pacotes do **Ubuntu 24.04 arm64** ([ports.ubuntu.com](https://ports.ubuntu.com/ubuntu-ports/)):

```text
libc6  libc6-dev  linux-libc-dev  libstdc++6  libstdc++-13-dev  libgcc-s1  libgcc-13-dev
libx11-6  libx11-xcb1  libxcb1  libxau6  libxdmcp6  libbsd0  libmd0  libwayland-client0  libffi8
```

Depois diga onde estão as coisas (PowerShell). Troque pelos seus caminhos:

```powershell
$env:R36S_SYSROOT = "D:\r36s\sysroot"
```

```powershell
$env:R36S_LLVM = "D:\llvm\bin"
```

```powershell
$env:CMAKE_PREFIX_PATH = "D:\r36s\rexglue-linux-arm64"
```

## 2. O jogo

Ponha os arquivos do jogo em uma pasta `jogo`, ao lado da pasta `projeto`:

```text
jogo/default.xex
projeto/stickoftruth_manifest.toml
```

Dentro de `projeto`, traduza o código do jogo:

```powershell
D:\r36s\rexglue-win-amd64\bin\rexglue.exe codegen stickoftruth_manifest.toml
```

Isso cria a pasta `generated`. **Ela é código do jogo: não publique.**

Agora configure e compile:

```powershell
cmake -S . -B out/r36s -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DCMAKE_TOOLCHAIN_FILE=../ferramentas/arm64.cmake" "-DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld -Wl,--allow-shlib-undefined -Wl,--export-dynamic-symbol=sched_yield -Wl,--export-dynamic-symbol=shm_open -Wl,--export-dynamic-symbol=shm_unlink"
```

```powershell
cmake --build out/r36s --target stickoftruth
```

O pacote `linux-arm64` traz a ferramenta de tradução para ARM, que não abre no PC. Se a compilação tentar usá-la, aponte para a de Windows: a tradução já foi feita no passo anterior.

## 3. A parte de vídeo

Dentro de `motor`, baixe o código do ReXGlue com o nome `sdk`:

```powershell
git clone -c core.autocrlf=false --recursive --branch v0.16.1 https://github.com/rexglue/rexglue-sdk sdk
```

Aplique as nossas mudanças e copie os arquivos novos:

```powershell
git -C sdk apply ../rexglue-0.16.1-r36s.patch
```

```powershell
Copy-Item novos\src\* sdk\src -Recurse -Force
```

Copie também o arquivo `lib/cmake/rexglue/rexglue_host_alloc_stub.cpp`, do pacote `linux-arm64`, para `sdk/cmake`. Depois:

```powershell
cmake -S . -B b-r36s -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DR36S_LEVE=ON "-DCMAKE_TOOLCHAIN_FILE=../ferramentas/arm64.cmake"
```

```powershell
cmake --build b-r36s --target rexgpu-xenos-vulkan
```

O resultado é `librexgpu-xenos-vulkanrd.so`. No cartão ele precisa se chamar **`librexgpu-xenos-r36srd.so`**.

## 4. Economia de memória (opcional, recomendado)

Sem esta peça o jogo gasta uns 140 MB a mais. Na raiz do repositório:

```powershell
& "$env:R36S_LLVM\clang.exe" --target=aarch64-linux-gnu "--sysroot=$env:R36S_SYSROOT" "--gcc-install-dir=$env:R36S_SYSROOT/usr/lib/gcc/aarch64-linux-gnu/13" -mcpu=cortex-a35 -fuse-ld=lld -O2 -shared -fPIC ferramentas/alivio.c -o alivio.so
```

```powershell
& "$env:R36S_LLVM\clang.exe" --target=aarch64-linux-gnu "--sysroot=$env:R36S_SYSROOT" "--gcc-install-dir=$env:R36S_SYSROOT/usr/lib/gcc/aarch64-linux-gnu/13" -mcpu=cortex-a35 -fuse-ld=lld -O2 ferramentas/alivio_teste.c -o alivio-teste
```

Faça igual com `ferramentas/vigia.c`, com saída `vigia`. Ele percebe quando um vídeo da história trava e faz o jogo seguir em frente.

## 5. Tire o peso

Passe o `llvm-strip` no executável, no motor de vídeo e nas bibliotecas do SDK. Sem isso são mais de 100 MB de sobra.

Pronto para o cartão: [INSTALACAO.md](INSTALACAO.md).

## Extra: converter uma cena

1. Compile o projeto também para Windows.
2. No PC, ponha a cena no lugar de `001_intro.bk2` e abra o jogo com `SP_FILMES_GRAVA=<pasta>` e `SP_FILMES_CORRE=1`. Ele grava a imagem em um arquivo `.yuv` de 640x360.
3. Compile `ferramentas/spvenc.cpp` com `-Iprojeto/src` e rode `spvenc cena.yuv cena.raw 640 360 6`.
4. Rode `python ferramentas/spvzip.py cena.raw cena.spv 640 360`.
5. Rode `python ferramentas/casca.py cena-original.bk2 casca.bk2 640 360`. A casca mantém a duração do vídeo e entra no lugar do original.

No cartão, o `.spv` e a casca vão em `south-park-teste/filmes`. O iniciador já procura estes nomes:

| Cena | Imagem | Casca |
|---|---|---|
| Abertura | `001_intro.spv` | `casca-intro.bk2` |
| Pais | `102_movein.spv`, `102_movein_a.spv`, `_b`, `_h` e `_j` | `casca-mudanca.bk2` |

Para outra cena, acrescente uma linha `cena` no iniciador, perto dessas.

## Extra: abertura rápida

`ferramentas/abertura_rapida.cpp` é a troca que fizemos na comparação de nomes de arquivos do ReXGlue. No aparelho ela tirou cerca de um minuto da abertura. Está aqui para estudo. Sem ela o jogo funciona igual, só demora mais para abrir.
