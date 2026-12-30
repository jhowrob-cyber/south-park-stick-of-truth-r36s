# South Park: The Stick of Truth no R36S (beta)

![Capa do projeto](capa.png)

Porte de fãs que faz a versão de Xbox 360 de *South Park: The Stick of Truth* rodar no **R36S**, um portátil com 1 GB de memória.
O código do jogo é traduzido no PC para o processador do aparelho (recompilação estática, com o [ReXGlue](https://github.com/rexglue/rexglue-sdk)), e a parte de vídeo foi adaptada para a placa Mali-G31.

**Portado por JhowRob ([jhowrob-cyber](https://github.com/jhowrob-cyber)) e Claude (IA da Anthropic).**

*English: fan port of the Xbox 360 version of South Park: The Stick of Truth to the R36S handheld, built with ReXGlue. No game files or game code are included; you need your own copy and a PC to build it. The documentation is in Portuguese.*

## Leia antes

- **O jogo não está aqui.** Nem os arquivos, nem o executável pronto. O executável é feito a partir do código do jogo, então cada pessoa precisa gerar o seu, com a própria cópia da versão de Xbox 360.
- **É preciso um PC para montar.** Ainda não é "copiar e jogar". A nossa parte já vem compilada em [Releases](https://github.com/jhowrob-cyber/south-park-stick-of-truth-r36s/releases); o jogo cada um compila com a própria cópia. Veja [COMPILAR.md](COMPILAR.md).
- **É uma versão beta.** A maioria das cenas ficou de fora e há defeitos conhecidos, listados abaixo.

## Como está rodando

![Gráfico do FPS em cada lugar, no teste 38 e na beta](imagens/fps.svg)

A beta foi medida em um R36S, em uma sessão de 6 minutos sem fechar sozinho:

| Lugar | Quadros por segundo |
|---|---|
| Dentro das casas | perto de 30 |
| Ruas | 20 a 26 |
| Prefeitura, com 9 personagens na tela | 21 |
| Logo depois de trocar de mapa | 6 a 14, por 3 a 8 segundos |

A cena do jogo é desenhada em 480x270 e ampliada para a tela.

### De onde veio o ganho

![Gráfico dos pedidos de desenho por imagem, antes e na beta](imagens/desenhos.svg)

O jogo pinta a cena com centenas de formas pequenas, uma por uma. Nós juntamos as formas parecidas e mandamos tudo de uma vez.

## O que funciona

- Som, músicas e falas.
- Salvar e carregar.
- A abertura e a cena dos pais, em versão mais leve.
- Menu próprio, com contador de FPS e créditos.

## O que falta

![Gráfico das cenas: 7 no jogo, 5 trocadas por 1 segundo e 156 fora](imagens/cenas.svg)

- **Cenas cortadas:** 156 dos 168 vídeos do jogo ficaram de fora. Veja [CENAS-CORTADAS.md](CENAS-CORTADAS.md).
- **Tela preta só com o personagem?** É normal, não travou. Ali passaria uma cena que ainda não está nesta versão. Espere alguns segundos que o jogo continua sozinho.
- O FPS cai por alguns segundos depois de trocar de mapa.
- Viagem rápida: uma versão anterior mostrava a tela verde e texturas trocadas. Fizemos uma correção, mas ela ainda não foi confirmada no aparelho.
- O jogo ainda não foi testado do começo ao fim.
- O aparelho esquenta (chegou a 81 °C) e o processador reduz a velocidade sozinho.

## Botões extras

| Botões | O que fazem |
|---|---|
| SELECT 3 vezes | Abre o menu do porte |
| SELECT + START por 2 segundos | Fecha o jogo |

## Dublagem

No nosso aparelho o jogo roda dublado parcialmente em português, com um pacote de falas à parte. **Esse pacote não está aqui.** Sem ele, o jogo fica com as vozes em inglês.

## Testado em

Um único aparelho:

- R36S (clone)
- Processador RK3326, 4 núcleos Cortex-A35 a 1,5 GHz
- Placa de vídeo Mali-G31, driver r13p0 (Vulkan 1.0.108)
- 1 GB de memória (o sistema enxerga 919 MB)
- Tela 640x480
- ArkOS 02022025, kernel 4.4.189

Em outros aparelhos ou sistemas pode não funcionar. Se testar no seu, conte como foi.

## O que tem em cada pasta

| Pasta | Conteúdo |
|---|---|
| `projeto/` | Configuração da tradução do jogo e os nossos ajustes no comportamento dele |
| `motor/` | As mudanças que fizemos na parte de vídeo do ReXGlue 0.16.1 |
| `lancador/` | O que vai para o cartão: iniciador, botões e tela de carregamento |
| `ferramentas/` | Peças menores: economia de memória, vídeo leve, abertura rápida |
| `licencas/` | Licenças dos projetos que usamos |

## Documentos

- [COMPILAR.md](COMPILAR.md): montar no PC
- [INSTALACAO.md](INSTALACAO.md): colocar no R36S
- [CENAS-CORTADAS.md](CENAS-CORTADAS.md): o que ficou de fora
- [CREDITOS.md](CREDITOS.md): quem fez o quê
- [LICENSE](LICENSE): a nossa parte é livre

## Aviso

Projeto de fãs, sem fins lucrativos e sem ligação com Ubisoft, Obsidian Entertainment, South Park Digital Studios, Comedy Central ou Microsoft. *South Park* e as demais marcas pertencem aos seus donos. Use por sua conta e risco.
