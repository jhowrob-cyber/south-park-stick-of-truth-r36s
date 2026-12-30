# Colocar no R36S

Antes, monte a sua cópia do porte no PC: [COMPILAR.md](COMPILAR.md).

**Faça uma cópia dos seus saves e do cartão antes de mexer.**

## Confira o aparelho

Testado só em um **R36S clone com ArkOS 02022025** (RK3326, Mali-G31, 1 GB, tela 640x480). Em outro sistema ou modelo pode não abrir.

## 1. Monte a pasta

Na pasta `ports` do cartão de jogos, deixe assim:

```text
ports/
  South Park The Stick of Truth.sh      (de lancador/)
  south-park-teste/
    carregando.raw                      (de lancador/south-park-teste/)
    gamecontrollerdb.txt                (de lancador/south-park-teste/)
    bin/                                (veja abaixo)
    jogo/                               (os arquivos do seu jogo)
```

Não mude o nome `south-park-teste`: o iniciador procura por ele.

### O que vai em `bin/`

- `stickoftruth` e `librexgpu-xenos-r36srd.so`, que você compilou.
- `alivio.so`, `alivio-teste` e `vigia`, do pacote em [Releases](https://github.com/jhowrob-cyber/south-park-stick-of-truth-r36s/releases) ou compilados por você.
- As bibliotecas do ReXGlue `linux-arm64` com final `rd`: todas as `librex...rd.so`, mais `libSDL3rd.so.0` e `libTracyClientrd.so`.
- Do Ubuntu 24.04 arm64: `ld-linux-aarch64.so.1`, `libc.so.6`, `libm.so.6`, `libdl.so.2`, `libpthread.so.0`, `librt.so.1`, `libresolv.so.2`, `libutil.so.1`, `libstdc++.so.6`, `libgcc_s.so.1`, `libX11.so.6`, `libX11-xcb.so.1`, `libxcb.so.1`, `libXau.so.6`, `libXdmcp.so.6`, `libbsd.so.0`, `libmd.so.0`, `libffi.so.8` e `libwayland-client.so.0`.

Elas ficam só nessa pasta. Nada do sistema do R36S é trocado.

### Os vídeos do jogo

Em `jogo/data/movies`, **não copie** os vídeos da lista de [CENAS-CORTADAS.md](CENAS-CORTADAS.md). Na primeira vez, o iniciador põe um vídeo de 1 segundo no lugar deles. Se você copiar os originais eles passam, mas muito devagar.

O `000_test_load.bk2` **precisa estar lá**: é ele que entra no lugar dos que faltam.

## 2. Abra

Em **Ports**, escolha *South Park The Stick of Truth*. Se não aparecer, atualize a lista de jogos.

A primeira vez demora mais.

## Botões do porte

- **SELECT 3 vezes:** menu com FPS e créditos.
- **SELECT + START por 2 segundos:** fecha o jogo.

Salve antes de fechar: o jogo fecha na hora.

## Se der problema

| O que acontece | O que fazer |
|---|---|
| Tela preta só com o personagem | É uma cena cortada, não travou. Espere alguns segundos. |
| "Falta o arquivo..." | O iniciador diz qual. Confira o nome e a pasta. |
| Fecha sozinho | Guarde o `RESULTADO-IMAGEM.txt`, que fica em `ports`, e abra uma *issue*. |
| Imagem estranha no cenário | Crie um arquivo vazio chamado `sem-grupos` em `south-park-teste` e abra de novo. |
| Ainda estranha | Crie também um chamado `passadas-antigas`. |
| Muito quente e lento | Dê uma pausa. O aparelho reduz a velocidade sozinho para se proteger. |

O relatório tem dados do aparelho, como memória, temperatura e controles ligados. Dê uma olhada antes de publicar.

## Para remover

Apague o iniciador e a pasta `south-park-teste`. Os saves ficam dentro dela: copie antes se quiser guardar.
