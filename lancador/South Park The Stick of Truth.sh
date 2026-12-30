#!/bin/bash
# South Park: The Stick of Truth no R36S - versao beta. So muda o modo do processador, e devolve ao sair.
# Adaptado para o R36S por jhowrob e Claude. Feito com ReXGlue.
AQUI=$(cd "$(dirname "$0")" && pwd)
D="$AQUI/south-park-teste"
B="$D/bin"
R="$AQUI/RESULTADO-IMAGEM.txt"
MALI=/usr/local/lib/aarch64-linux-gnu/libmali-bifrost-g31-rxp0-gbm.so
tela() { echo "$1"; { printf '\n%s\n' "$1" > /dev/tty1; } 2>/dev/null; }
# Guarda os 3 ultimos relatorios: abrir o jogo de novo apagava o da queda.
G="$D/relatorios"
mkdir -p "$G"
if [ -s "$R" ]; then
  [ -f "$G/2.txt" ] && mv -f "$G/2.txt" "$G/3.txt"
  [ -f "$G/1.txt" ] && mv -f "$G/1.txt" "$G/2.txt"
  cp "$R" "$G/1.txt"
fi
{
  echo "South Park R36S - beta 1 (teste 43)"
  date
  head -n 4 /proc/meminfo
  ls -l "$MALI" /dev/dri /dev/fb0 /dev/input
  cat /proc/bus/input/devices
} > "$R" 2>&1
for f in bin/ld-linux-aarch64.so.1 bin/stickoftruth bin/librexgpu-xenos-r36srd.so gamecontrollerdb.txt jogo/default.xex jogo/xbox_data.oaf carregando.raw; do
  if [ ! -f "$D/$f" ]; then
    echo "FALTA: south-park-teste/$f" >> "$R"
    tela "South Park: falta o arquivo $f"
    sleep 6
    exit 1
  fi
done
if [ ! -f "$MALI" ]; then
  MALI=/usr/lib/aarch64-linux-gnu/libmali-bifrost-g31-rxp0-wayland-gbm.so
fi
chmod +x "$B/ld-linux-aarch64.so.1" "$B/stickoftruth" 2>/dev/null
rm -f "$D/quadros.csv"
rm -rf "$D/logs"
# A memoria do jogo fica em /dev/shm. Se ele for fechado a forca, a sobra prende a RAM ate reiniciar.
limpa() {
  for q in /dev/shm/xenia_memory_*; do
    [ -f "$q" ] && echo "sobra de memoria apagada: $(du -k "$q" | cut -f 1) kB" >> "$R" && rm -f "$q"
  done
}
limpa
# Video de abertura: chega em pedacos (intro-1, intro-2...) e e montado aqui uma vez so.
V="$D/jogo/data/movies/001_intro.bk2"
if [ ! -f "$V" ] && [ -f "$D/intro-1" ]; then
  tela "South Park: montando o video de abertura..."
  cat "$D"/intro-[1-6] > "$V.tmp" 2>> "$R"
  if [ "$(md5sum "$V.tmp" | cut -c 1-32)" = "dcecd9dd7ea31f00d6e9ed2c32d1ca13" ]; then
    mv "$V.tmp" "$V" && rm -f "$D"/intro-[1-6]
    echo "video de abertura montado" >> "$R"
  else
    echo "video de abertura: pedacos incompletos" >> "$R"
    rm -f "$V.tmp"
  fi
fi
# Abertura curta (so a logo final): a inteira levava uns 7 minutos. A inteira fica guardada ao lado.
if [ -f "$D/abertura-curta" ]; then
  if [ "$(md5sum "$D/abertura-curta" | cut -c 1-32)" = "75dd667e4adf987c2b3e57e316c53fe7" ]; then
    [ -f "$V" ] && [ ! -f "$D/abertura-inteira" ] && mv "$V" "$D/abertura-inteira"
    mv -f "$D/abertura-curta" "$V" && echo "abertura curta em uso" >> "$R"
  else
    echo "abertura curta: arquivo incompleto, segue com a inteira" >> "$R"
  fi
fi
# Cena da mudanca (102_movein): sem ela o jogo para depois de criar o personagem. Uma por tom de pele.
if [ -f "$D/mudanca-curta" ]; then
  if [ "$(md5sum "$D/mudanca-curta" | cut -c 1-32)" = "8ab56fe29a878aef5ce41ae44a4a19f2" ]; then
    for q in "" _a _b _h _j; do
      W="$D/jogo/data/movies/102_movein$q.bk2"
      [ -f "$W" ] || { cp "$D/mudanca-curta" "$W.tmp" && mv "$W.tmp" "$W"; } 2>> "$R"
    done
    echo "cena da mudanca curta em uso" >> "$R"
  else
    echo "cena da mudanca: arquivo incompleto" >> "$R"
  fi
fi
# As duas cenas de verdade (abertura e pais), convertidas para o R36S. No lugar do video do jogo fica uma casca pequena,
# e a imagem vem de filmes/<nome>.spv. So troca quando as duas partes existem.
P="$D/filmes"
export SP_FILMES="$P"
cena() {
  [ -s "$P/$1.spv" ] && [ -s "$P/$2" ] || { echo "cena $1: sem versao leve" >> "$R"; return; }
  W="$D/jogo/data/movies/$1.bk2"
  if ! cmp -s "$P/$2" "$W"; then
    cp "$P/$2" "$W.tmp" 2>> "$R" && mv "$W.tmp" "$W"
  fi
  echo "cena $1: convertida em uso" >> "$R"
}
cena 001_intro casca-intro.bk2
cena 102_movein casca-mudanca.bk2
cena 102_movein_a casca-mudanca.bk2
cena 102_movein_b casca-mudanca.bk2
cena 102_movein_h casca-mudanca.bk2
cena 102_movein_j casca-mudanca.bk2
# Videos da historia que ainda nao estao no cartao: sem o arquivo o jogo fica preto para sempre.
# No lugar entra um de 1 segundo. Para ter a cena de verdade basta copiar o video por cima.
N="$D/jogo/data/movies/000_test_load.bk2"
if [ "$(md5sum "$N" 2>/dev/null | cut -c 1-32)" = "8ecb56a0f18ced1caae7369d4f703d2b" ]; then
  K=0
  for q in 110_kkkintro 114_clydefight 116_clydedefeat 122_yard_attack 124_clydestick 125_door_a 125_door_b 125_door_c \
    135_craig 136_detention1 140_detention2 141a_detention3 141b_monitor 142_jailbreak 146_knighted 147_assault \
    149_giggling 149b_cartman 149e_jimmy 152_defeated 154_victory01 158_abduction 163_panel_1 163_panel_2 \
    163_panel_3 163_panel_4 163_panel_5 163_panel_a 163_panel_b 163_panel_c 166_crash 168_government \
    170_snowman 206_news 212_kyle 214_taco_bell 218_stan 220_army_cart 222_army_kyle 223_cartman \
    223_kyle 224_fight_cart 224_fight_kyle 224_kyle 226_cartman 226_fight_cart 226_fight_kyle 227_cartman \
    227_kyle 228_clyde 232_clyde_house 238_gnomes 240_shrink 244_parents 244_parents_a 244_parents_b \
    244_parents_h 244_parents_j 246_dresser 246_dresser_a 246_dresser_b 246_dresser_h 246_dresser_j 247_chase \
    247_chase_a 247_chase_b 247_chase_h 247_chase_j 248_defeated 248_defeated_a 248_defeated_b 248_defeated_h \
    248_defeated_j 300a_timmy 300b_timmy 301_intro 306_mr_slave 307_passport 307b_assault 308_frog \
    309a_sparrow 309b_sparrow 310_guards 311_catatafish 312_slave_end 315_bat 318_inspire 320_fightloop \
    320b_fighting 322_cheater 323_defeated 380a_photo 380b_photo 380c_photo 380d_photo 380e_photo \
    380f_photo 380g_photo 380h_photo 380i_photo 380j_photo 380k_photo 380l_photo 381a_jimmy \
    381b_jimmy 381c_jimmy 429_boss 432a_nz_kenny 433_defeated 436_end 450_nuke 516_mr_kim \
    526_hankey_st 528_hankey_end 580a_shelly 580a_stan 580b_defeated 580c_stan 604_council 612_monica \
    616_heidi 636_clinic 640_doctor 642_records 643_randy 644_randy 645_failure 646a_hallway \
    646a_success 646b_battle 646c_randy 647a_documents 647b_girls_end 648a_vent 648b_vent 648c_vent \
    700_goths 708b_goth_pta 708c_dance 708e_goth_join 802_pta_intro 803_randy 808_conference 810_zombie \
    811_return 901_canada 908_prince 910_earl_st 911_minister 912_earl_end 916_prince 920_bishop_end \
    922_prince 926_duke comm_upgrade spds_credits; do
    W="$D/jogo/data/movies/$q.bk2"
    if [ ! -f "$W" ]; then
      [ "$K" -eq 0 ] && tela "South Park: preparando as cenas, so desta vez..."
      cp "$N" "$W.tmp" 2>> "$R" && mv "$W.tmp" "$W" && K=$((K + 1))
    fi
  done
  echo "cenas curtas colocadas: $K" >> "$R"
else
  echo "cenas curtas: 000_test_load.bk2 falta ou esta diferente" >> "$R"
fi
# Abertura rapida: as 4 logos dao lugar ao video de 1 segundo. As originais ficam guardadas em aberturas-originais.
# Para voltar a ver as logos, crie um arquivo vazio chamado abertura-completa em south-park-teste.
O="$D/aberturas-originais"
if [ -f "$D/abertura-completa" ]; then
  for q in 000_ubisoft 000_obsidian 000_spds 000_autodesk; do
    [ -f "$O/$q.bk2" ] && cp "$O/$q.bk2" "$D/jogo/data/movies/$q.bk2" 2>> "$R"
  done
  echo "abertura: completa" >> "$R"
elif [ "$(md5sum "$N" 2>/dev/null | cut -c 1-32)" = "8ecb56a0f18ced1caae7369d4f703d2b" ]; then
  mkdir -p "$O"
  for q in 000_ubisoft 000_obsidian 000_spds 000_autodesk; do
    W="$D/jogo/data/movies/$q.bk2"
    [ "$(stat -c %s "$W" 2>/dev/null)" = "296044" ] && continue
    # So troca depois que a original estiver guardada inteira.
    if [ -f "$W" ] && [ ! -f "$O/$q.bk2" ]; then
      cp "$W" "$O/$q.tmp" 2>> "$R" && cmp -s "$W" "$O/$q.tmp" && mv "$O/$q.tmp" "$O/$q.bk2"
    fi
    if [ -f "$O/$q.bk2" ] || [ ! -f "$W" ]; then
      cp "$N" "$W.tmp" 2>> "$R" && mv "$W.tmp" "$W" && echo "abertura rapida: $q" >> "$R"
    fi
  done
fi
ls -l "$D/jogo/data/movies" | wc -l >> "$R" 2>&1
[ -f "$V" ] || echo "aviso: falta o video 001_intro, o jogo fica preto depois do menu" >> "$R"
# Pedacos grandes voltam para o sistema assim que o jogo libera.
export MALLOC_ARENA_MAX=2 MALLOC_MMAP_THRESHOLD_=65536 MALLOC_TRIM_THRESHOLD_=131072
{
  echo "---- memoria extra possivel"
  cat /proc/swaps
  ls -d /sys/block/zram* /sys/class/zram-control 2>/dev/null
  zcat /proc/config.gz 2>/dev/null | grep -E 'ZRAM|ZSWAP|CONFIG_SWAP=|FRONTSWAP'
  find "/lib/modules/$(uname -r)" -name '*zram*' 2>/dev/null
  id -un
  df -k /dev/shm "$D"
} >> "$R" 2>&1
# Memoria comprimida (zram): o que esta parado no sistema e apertado dentro da propria RAM e sobra espaco para o jogo.
# Vale so enquanto o jogo esta aberto; ao fechar volta como era. Nada e gravado no cartao.
# Para desligar, crie um arquivo vazio chamado sem-zram em south-park-teste.
if [ ! -f "$D/sem-zram" ]; then
  rm -f "$D/zram-pronta"
  sudo -n sh -c 'Z=/sys/block/zram0
livre() { grep -E "^(MemFree|MemAvailable|SwapFree)" /proc/meminfo | tr -s " " | tr "\n" " "; }
[ -e "$Z/disksize" ] && [ -b /dev/zram0 ] || { echo "zram: nao existe"; exit; }
grep -q . /proc/swaps && [ "$(wc -l < /proc/swaps)" -gt 1 ] && { echo "zram: ja existe outra troca"; exit; }
[ "$(cat "$Z/disksize")" = "0" ] || { echo "zram: ja em uso"; exit; }
echo "zram antes: $(livre)"
echo 201326592 > "$Z/disksize" && mkswap /dev/zram0 > /dev/null 2>&1 && swapon -p 100 /dev/zram0 || { echo "zram: nao ligou"; echo 1 > "$Z/reset"; exit; }
echo "zram ligada: $(livre)"
# Pede bastante memoria por um instante, antes do jogo: o que esta parado vai para a parte comprimida.
a=0; while read -r x y z; do [ "$x" = "MemAvailable:" ] && a=$y; done < /proc/meminfo
timeout 20 dd if=/dev/zero of=/dev/null bs=$((a / 1024 + 40))M count=1 2>&1 | tail -n 1
echo "zram depois: $(livre) $(cat "$Z/mm_stat" 2>/dev/null)"
touch "$2"
n=0
while kill -0 "$1" 2>/dev/null; do
  sleep 1; n=$((n + 1))
  [ $((n % 30)) -eq 0 ] && echo "$n s: $(livre) $(cat "$Z/mm_stat" 2>/dev/null)"
done
swapoff /dev/zram0 && echo 1 > "$Z/reset"' x "$$" "$D/zram-pronta" > "$D/zram.txt" 2>&1 &
  for q in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22; do
    [ -f "$D/zram-pronta" ] && break
    grep -qE 'nao existe|ja existe|ja em uso|nao ligou|password|denied' "$D/zram.txt" 2>/dev/null && break
    sleep 1
  done
fi
{ echo "---- quem ocupa memoria antes do jogo (KB)"; ps -eo rss,comm --sort=-rss | head -n 9; } >> "$R" 2>&1
# Botoes: o mapa do R36S fica em south-park-teste/gamecontrollerdb.txt
export SP_VULKAN="$MALI" SP_TELA=1 SP_CARREGANDO="$D/carregando.raw" SP_CACHE="$D/shaders-prontos-26.bin"
# O jogo nao usa nada abaixo de 87 MB; comecar em 86 deixa a janela ir ate 212.
export SP_GPU_BASE=86 SP_GPU_TAM=126
# O jogo ja chegou a 219 MB na rua. Com a memoria comprimida ligada cabe uma janela 8 MB maior, ate 220.
[ -f "$D/zram-pronta" ] && export SP_GPU_TAM=134
echo "janela da placa: $SP_GPU_BASE + $SP_GPU_TAM MB" >> "$R"
# Divide quadros pesados: a memoria temporaria da placa nao aguenta muitos vertices num envio so.
export SP_VERTICES=8000
# E nao deixa os envios se acumularem nela: a soma dos que ainda estao na placa tambem tem limite.
export SP_JUNTOS=8000
# Areas de desenho estreitas nao podem ter a altura maxima do console: a placa cai ao usa-las.
export SP_ALTURA=2048
# Cada etapa de desenho pesa como 3750 vertices: poucas ficam juntas na placa.
export SP_ETAPA=2500
# No maximo 2 etapas vivas na placa: ela so tem espaco para 8 areas temporarias.
export SP_PASSES=2
# So mostra imagem nova, e reaproveita as listas de dados ja gravadas.
# O que ja subiu para a placa continua valendo; por garantia, tudo sobe de novo a cada 60 quadros.
export SP_VALE=60
# Anota a cada 10 s onde foi o tempo da thread de video. So le o relogio, nao interrompe nada.
export SP_TEMPOS=1
# Passadas da placa: de umas 20 por imagem para 2 a 4. Para desligar, crie um arquivo vazio chamado
# passadas-antigas em south-park-teste.
export SP_PASSADA=127
[ -f "$D/passadas-antigas" ] && export SP_PASSADA=0
# Junta desenhos seguidos do cenario num so, com ate 6 imagens. Para desligar, crie um arquivo vazio
# chamado sem-grupos em south-park-teste.
export SP_GRUPO=6
[ -f "$D/sem-grupos" ] && export SP_GRUPO=0
export SP_SO_NOVO=1 SP_REUSA=1 SP_ESCONDE="$D/invisiveis.txt"
# Medidor de processador desligado: ele interrompia as esperas pela placa.
rm -f "$D/amostra.txt" "$D/medindo"
echo "medidor desligado" >> "$R"
# Devolve ao sistema a memoria de envio parada ha 3 segundos.
export SP_ENXUGA=3000
# SELECT + START por 2 segundos fecham o jogo.
export SP_SAIR=1
# SELECT 3 vezes abre o menu. O arquivo guarda se o FPS aparece.
export SP_MENU="$D/menu.txt"
# O jogo perguntava sem parar se a placa ja terminou: ocupava um nucleo inteiro e esquentava.
export SP_ESPERA_US=500
# Grava e manda os envios em outra thread. 0 volta ao jeito antigo.
export SP_FILA=24
# Conta os vertices de verdade, e nao cada repeticao: metade dos cortes. Tirar a linha volta ao antigo.
export SP_INDICES=22000
# Tamanho da imagem: 3 = 480x270, 4 = 640x360 (o antigo).
export SP_ESCALA=3
# Os efeitos de som (eco, graves, limitador) continuam fora, para aliviar o processador. 0 volta ao antigo.
export SP_SOM=1
# O jogo calculava 30 vezes por segundo mesmo com 7 imagens na tela. 66 = no minimo 15 vezes. Apagar volta ao antigo.
export SP_PASSO=100 SP_SOBRA=80
# Anota de 10 em 10 segundos quais partes do jogo ocupam o processador.
export SP_TAREFAS=1
# Peca do cenario para de se mexer depois de repetir 2 vezes; painel e dicas em uma conta sim, outra nao; tecla repetida nao vai para o cenario.
export SP_CENARIO=2 SP_PAINEL=2 SP_TECLA=1
# O cenario e desenho vetorial. Sem a beirada extra que suaviza cada cor, e com curvas mais simples, sobra 1/3 dos pontos.
# Apagar as duas linhas volta ao antigo.
export SP_SEMBORDA=1
export SP_CURVA=12,12
# Som do jogo: 1 ligado, 0 mudo como antes.
SOM=1
# Falas em portugues: 1 instala (uma vez so), 0 tira e volta ao ingles.
DUBLAGEM=1
FALAS="$D/jogo/data_en/global/audio/sound_bank/localization"
PACOTE="$D/dublagem.tar"
{
  echo "---- som e dublagem"
  if [ "$SOM" -eq 1 ]; then
    for h in "$HOME" /home/ark /root; do
      if [ -f "$h/.asoundrc" ] && [ "$h" != "$D" ]; then cp -f "$h/.asoundrc" "$D/.asoundrc"; echo "ajuste de som: $h/.asoundrc"; break; fi
    done
    cat /proc/asound/cards 2>&1
    ls /etc/asound.conf /usr/lib/aarch64-linux-gnu/libasound.so.2 2>&1
  fi
  if [ "$DUBLAGEM" -eq 1 ] && [ ! -f "$D/dublagem-instalada" ] && [ -f "$PACOTE" ]; then
    LUGAR=$(df -Pk "$D" | awk 'NR==2 {print $4}')
    if [ "$(md5sum "$PACOTE" | cut -d ' ' -f 1)" != "8a61efec0072d32e2de4814e42495c7b" ]; then
      echo "dublagem: pacote incompleto, nada instalado"
    elif [ "${LUGAR:-0}" -lt 400000 ]; then
      echo "dublagem: falta espaco no cartao ($LUGAR KB)"
    else
      tela "South Park: instalando a dublagem, so na primeira vez"
      mkdir -p "$FALAS"
      if tar -xf "$PACOTE" -C "$FALAS" --no-same-owner --no-same-permissions -m; then
        sync
        touch "$D/dublagem-instalada"
        echo "dublagem: instalada agora"
      else
        echo "dublagem: a instalacao falhou"
      fi
    fi
  elif [ "$DUBLAGEM" -eq 0 ] && [ -f "$D/dublagem-instalada" ] && [ -f "$PACOTE" ]; then
    tar -tf "$PACOTE" | grep '\.wem$' | while IFS= read -r q; do rm -f "$FALAS/$q"; done
    rm -f "$D/dublagem-instalada"
    echo "dublagem: retirada"
  fi
  echo "falas soltas na pasta: $(ls "$FALAS" 2>/dev/null | wc -l)"
} >> "$R" 2>&1
if [ "$SOM" -eq 1 ]; then
  export SDL_AUDIO_DRIVER=alsa,dummy SDL_AUDIO_DEVICE_SAMPLE_FRAMES=1024 SP_OUVE=1
  AUDIO="--apu.mute=false --apu.force_stereo=true --apu.max_queued_frames=16"
else
  export SDL_AUDIO_DRIVER=dummy
  AUDIO="--apu.mute=true"
fi
export SP_YIELD_US=500 SP_PAUSA_US=500 HOME="$D" XDG_DATA_HOME="$D" XDG_CONFIG_HOME="$D"
L="$B:/usr/local/lib/aarch64-linux-gnu:/usr/lib/aarch64-linux-gnu:/lib/aarch64-linux-gnu"
tela "South Park: abrindo..."
cd "$B" || exit 1
# Peca que evita gastar uns 140 MB com decodificadores de audio parados. So entra se passar no teste.
PECA=""
if [ -f "$B/alivio.so" ] && [ -f "$B/alivio-teste" ]; then
  SEM=$(timeout 40 ./ld-linux-aarch64.so.1 --library-path "$L" ./alivio-teste 2>&1)
  COM=$(timeout 40 ./ld-linux-aarch64.so.1 --library-path "$L" --preload ./alivio.so ./alivio-teste 2>&1)
  PASSOU=$?
  {
    echo "---- peca de memoria"
    echo "sem: $SEM"
    echo "com ($PASSOU): $COM"
  } >> "$R"
  if [ "$PASSOU" -eq 0 ]; then
    PECA="--preload ./alivio.so"
    echo "peca em uso" >> "$R"
  else
    echo "peca NAO usada" >> "$R"
  fi
fi
rm -rf "$D/rastro"
mkdir -p "$D/rastro"
# export SP_RASTRO="$D/rastro"   (so para medir a placa)
# Cortes de trabalho inutil na placa (7 = todos) e medidor de tempo
# 32 = leitura leve das imagens (teste 26)
export SP_RAPIDO=63
# Processador e memoria em modo desempenho so durante o jogo, sem passar do maximo do sistema.
# Quem devolve o modo antigo e este ajudante, mesmo que o jogo ou este script caiam. A 85 graus ele desiste.
sudo -n sh -c 'O=""
volta() { for x in $O; do echo "${x#*=}" > "${x%%=*}"; echo "devolvido: ${x%%=*} $(cat "${x%%=*}")"; done; O=""; }
for g in /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor /sys/class/devfreq/*dmc*/governor /sys/class/devfreq/*gpu*/governor; do
  [ -f "$g" ] || continue
  v=$(cat "$g")
  if [ "$v" = performance ]; then echo "$g ja estava em performance"; continue; fi
  if echo performance > "$g"; then O="$O $g=$v"; fi
  echo "$g: $v, agora $(cat "$g")"
done
while kill -0 "$1" 2>/dev/null; do
  c=$(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null)
  if [ -n "$O" ] && [ "${c:-0}" -ge 85000 ]; then echo "quente demais: $c"; volta; fi
  sleep 2
done
volta' x "$$" > "$D/desempenho.txt" 2>&1 &
# Desenhos que nao mudam nada na tela (conferidos por foto no PC). Apagar a linha seguinte traz todos de volta.
# = peca de cenario, * nuvem do menu, + mascara que so some junto da nuvem.
set -f
printf '%s\n' 'b6c9863f710683ec' '642d98f56c7bae0f' 'a3674b7803e21696' 'f78ebd9c5db272b7' 'f7be0a4bbc1ced78' '89e9551a41b0c462' \
  '26e600f0904cfc2b' '9c5cac81f6250c25' '*d9c0462642c4b376' '*665724e1fae8ecc1' '*1f3ef1a06dd6bde2' '*97fa016dbe8ac9f7' '+1e6883fccde1f688' '+db4f0c0180396565' \
  '+c4fcad31cb415ff8' '+31c4a9dc3726d3a6' '+ae6a2c692937bf43' '+001f2b3152d84f8e' '=0175c12a3f40e1be' '=037651722a9c76ac' \
  '=05cd03ade38a3370' '=06b3321a052fb57c' '=06ce18f8c28d1373' '=070922175ceeda3d' '=07aef14249d59ae5' '=0846d45b85db9795' \
  '=095e188011c183ce' '=0e05fba2d4fa611d' '=0f4c6b48ebc0cff3' '=10772ffcec6ada10' '=12c5aa7f293b2484' '=1335d5620da0926c' \
  '=15125a0ed1098c09' '=1861000185e3a1f8' '=18d8846c60604339' '=1e25ac9a8e3f7a76' '=1ebab4764e817007' '=1f32381c91f449ed' \
  '=24f1642b43e09664' '=251d232897d73ba5' '=256382424fe7a051' '=2584af6864402bef' '=25eead5ca89b8cca' '=261c7b298fe0cf31' \
  '=267f662b2ba4b539' '=27109a4cfe04217b' '=27833dd72558324a' '=27d79fa08a3bcda9' '=29a4f675c9addbe8' '=2b98932e42acd4a2' \
  '=2f5307949bfbbd9e' '=2fad313fa35f5650' '=352a15b2e35f5be5' '=369622a72c48490b' '=3743b301b7fbff84' '=384ed8176c7cb1b8' \
  '=394fdd5d9267a4d0' '=3d154793cce1de42' '=3d488658e2956f77' '=3db0b4b895333a54' '=3e4195e9db2897b1' '=3f56ddb345d380d7' \
  '=40d82f38aa88c874' '=40f9b75431e301a5' '=4242f81673c4080e' '=4412d2d4ec056b22' '=44a6b974cbc373ed' '=454326960bf6f467' \
  '=473ebe7626d418cb' '=477981c3b4585c26' '=484045bafb044127' '=4b1ff2748b5af411' '=4c8ddee3465d2e10' '=4d2349228540864b' \
  '=4e15037ca2947c2f' '=4fd6c09b204d539e' '=506c5d70ae5471bb' '=53123192d7103ab7' '=554d454d46307f92' '=55588c305ec424b4' \
  '=55da14e2169d4116' '=55df842cca03c7cf' '=5974497a67487880' '=5a477afde91cfbd3' '=5c0991cd1756ad54' '=5cf760e620015e52' \
  '=5d06d986f7f99279' '=5e2d1d9ecc3b02d1' '=626edc2bbb3799b5' '=64a67c86f45b0ad3' '=6530656468aff9f7' '=6578a532f51e7e3c' \
  '=6639ab38b1faa69e' '=69b1f41a798d4e48' '=6bf8454d8f5e122c' '=6c5b5fe2b0ad2f3e' '=6c6d47fbf5d19b20' '=6d30b91420b6bade' \
  '=6d85e71c00ff5456' '=6e1dac8ab79ac0eb' '=711d2e6d4a8f25d5' '=71601e47691dfa46' '=719e8992b7addad6' '=72e3ca17ab014c0d' \
  '=7879c2513879b44f' '=789aa9bb56e7898f' '=7956d4d4c305549f' '=7c7db6834b256d0c' '=808cb0e98c417323' '=81b1e833d3b67074' \
  '=82a1021c4e0d3233' '=83b26a9e806693ef' '=83c99b937842f31f' '=84d8e7738acc1cb4' '=8545b5c847024220' '=88f908c7cb0af311' \
  '=8b27d0c878d28bc0' '=8bba3598c12f1dab' '=8e298b7bbfe400a9' '=8e5690fdcfdf501a' '=8ea37155d641f62b' '=8edb8557ae0e6d51' \
  '=8f10f771c8c044ce' '=8fbd0f5b5d387d39' '=903df1a4ad27295c' '=904830511e455431' '=911e31713d6bb7fe' '=94fdeaa2eac84edb' \
  '=95977ba56be9b317' '=97c11c1e98c0c913' '=99b40063537d1f32' '=9a54905c2a2e89ba' '=9d4ff05af45805e5' '=9dc7a0e6493fe056' \
  '=9e0b0a3e08f083b2' '=9e440e66e058990f' '=a3e8383c2750f09a' '=a5456715f7bad758' '=a54f429f48ea2e44' '=a678a5c2e82b9107' \
  '=a9c9b1bd38556638' '=aa8455372f6b0d4c' '=ab0418cf9035eee1' '=abf69b49908c1e48' '=acdf3e3ba8c783fa' '=b01d70a604840c5e' \
  '=b030b98ea31b4d3d' '=b0ccfc7dbb74e600' '=b4dc6f0becbbb5f4' '=b6c90761665dfe70' '=b70256db6851c159' '=b7607409c3344728' \
  '=bfa94eba5d3854b2' '=bff81fef359dedf2' '=c2c7dddb7a15a590' '=c47755eec0c6f91f' '=c4cb229d1569b241' '=c4e12b67dbb03a77' \
  '=c4eb7cc725615504' '=c5e16c0b848fd5f2' '=c8225aaa8fef1a2d' '=c8a874f828401ffd' '=c9ab01ee7b98d0ea' '=ca89b6164560b2ad' \
  '=cb8dec69d8f5ab53' '=cc96caebc4032910' '=cc97d139471b369b' '=cda1a3007f231c46' '=ce11244c1c0f0e53' '=ce589624a17ac9fb' \
  '=d53518b494ec7a0f' '=d7c0ae8ce0796215' '=deccfafb2f144b83' '=df97cf7eb6fd5e26' '=e2a31c81c8b08dec' '=e389e56c2d09e7b6' \
  '=e82aee6654b83d29' '=e87ac5b899cd67e2' '=e8fb1072d7bc9dad' '=eb194d6250f309fb' '=eb4cf37d52942ee5' '=ed65536046539018' \
  '=edac87e036c81098' '=ee6ec7cb790e91c0' '=f080e05354ce0491' '=f22d80c1dde56783' '=f4e9add32f50b607' '=f4eef7ef37a26fde' \
  '=f614a6c7db4da813' '=fbf131c3bf90a0ff' '=fd9e65af540d43f3' '=fe42cdb871030a59' '=fed76e2eabbf2c74' '=ff27b60c9ffe96e0' \
  '=ffa150dc2c946b9a' '=0134dcf3e1418d8c' '=02351111888b8ac9' '=032543d41529c4f9' '=05185c657c968b18' '=0916895b64e89f1e' \
  '=0a9e16b5f7f964c1' '=0c5a05ebfee08a07' '=1051a036f8c53885' '=1059b306bb03abd3' '=12b914fe393f045e' '=13974d83262acf4f' \
  '=17361a2b88cda18b' '=1777d4d797cb8bd0' '=17ed5c47a9222251' '=1847726ad93c2cab' '=1a2a4cf618bd0f92' '=1b88cf005b41e7d4' \
  '=1c081d2b661c0b1e' '=1c98ad5ecef20b2a' '=22242ba7f68729b4' '=222ac7ff22346cd1' '=23cd9e7a3f0c1b8a' '=248c6e5e5b405b29' \
  '=2863eb1c3b3cd2b0' '=28b3e29943f04296' '=2a09abd67b038202' '=2ba7810abe93f88f' '=2e0d30cd2fec9a67' '=2e7de1c1855dbab2' \
  '=2f2a76fc306a0ffa' '=2f82d0e59b23e202' '=362499f0f57ae71d' '=3801f792d2b48ff9' '=3889df3d9377c5c3' '=393a6ac508d75e90' \
  '=39c59bfd2d03de75' '=3b843765e3ae704c' '=3c6771bbd83ab416' '=3db54823e9122e49' '=3df9152cbc86a6fd' '=3f4edfecb712beac' \
  '=41c345853e169726' '=421f3319ddabee5d' '=439148ff579087af' '=447c6062d849743d' '=44abb50ca02c1b57' '=4673a982061b0077' \
  '=46972f42a56b7873' '=49007e418f2b707c' '=49a8fa951836c37d' '=49d7a1a0c8126733' '=4ca79c835659b0e1' '=4ea45cdf25f1e616' \
  '=51da035a49e8127e' '=5261a6938ba22a41' '=53408bff678303cd' '=549a5c0683edc617' '=5560cf3083833273' '=5845cf4992c93a76' \
  '=585a0556d09d97fa' '=587315580c80c2f6' '=596886bc4aa4e06c' '=5a68065a81688412' '=5b140e9716631e25' '=5c1627e92af3d4d1' \
  '=5cfcfea0aaaae8b3' '=5ee47ebb503f9bfe' '=5fd553f69762fc99' '=64d183664ff8781a' '=655c0c7f89c9518a' '=664d23ae7d2f6351' \
  '=67035dd725e25989' '=69eeab7ba2e9cb56' '=6bdd9ecea674573e' '=6d9e4e9dd0e44491' '=6f430865cafff322' '=731089d30ced929f' \
  '=73496adcf1783778' '=75b02f4a96aa3a67' '=7689a11c54b80f35' '=769762e67ab083fd' '=780436d2fe6ccbfc' '=7a6410255266ed8f' \
  '=7be3fcc6cf644fa0' '=7cdf8918a0f32ffb' '=7e97d7756d0753c7' '=7f91f972fbed43e5' '=8027726f3173475c' '=80f26ab3a9e6a3fc' \
  '=80fec941da7b1cc6' '=81012b036d8c3263' '=8123824deccbcbcb' '=82f7da0a2254c524' '=839d338c402d2391' '=84f06572842697c1' \
  '=84fab9a865d5e248' '=871591515dd1e341' '=87e6011ca59ffbac' '=88ff42a45c976a19' '=890c52548f36fafb' '=891b88cdfc838368' \
  '=891bf44a26941d86' '=8a4867c55bcb6132' '=8a8271e8222d1bf0' '=8b39909f8804f912' '=8bb7fb1ba83b986b' '=8cd606235c97a4c5' \
  '=8e7628c6c367b30e' '=8ea8110f9f75b829' '=8f493b4fc4868dfd' '=91f1f0f0e3432f93' '=945d67e047030a68' '=969179ce41db595b' \
  '=9823b0a2df615aa2' '=987c2ea7484595fe' '=99b0f7d6962efe84' '=9ca60364dd847b71' '=a05c5e131da1e129' '=a2d910731fa51627' \
  '=a8758fc4ba5e50a1' '=a8c14aa536372e59' '=aabeb0cd68ca785d' '=abf5c12cd76f34a3' '=acdf00d682651c6a' '=ae44f11330fb766f' \
  '=aec58f97ce4bc232' '=b23550148f78a3cd' '=b3791669d77c47b2' '=b580d521ce55633a' '=b5a1f53ed72d700d' '=b7cde68442f43216' \
  '=bb3c75a05b4395e8' '=bc486f28c00272e3' '=bc70accee6711a76' '=c139931a0db6da93' '=c29abc2b6d4e1da2' '=c2f566c33d41c5f5' \
  '=c405687242d65a71' '=c4f271cbeea8c1a4' '=c72f09a9b1273ba6' '=ca812b24f129d12a' '=cae754053f7524e9' '=cb31d495c39d9404' \
  '=d3be140adf66f1e8' '=d49d882faef2d506' '=d4d1213197de06ed' '=d9f62148c5dc0380' '=da311032ade8c360' '=daebcb9c329da501' \
  '=db02cc8bfc0855d1' '=db56c3ec3d994346' '=dcc334c31284bbf6' '=e0949120cc7a873d' '=e0bfcf47ec2a73be' '=e11dbb40a4e45617' \
  '=e19cf9b5e65478d8' '=e29c0621943dd45c' '=e3a736dfc33d6d59' '=e3d8a90fba779146' '=e41e65b5a1278763' '=e4982a546191ffd1' \
  '=e620f3a4a7490865' '=e8010747f78f4921' '=ea0be00122511e1a' '=ea1aecb6733becb1' '=eb08c09871285b65' '=ec42f58c0819feb9' \
  '=ed9bcde54f897530' '=ef51779c8e2471da' '=f05119221221db79' '=f0b87877d81deb5f' '=f0de2c7d16706061' '=f11c39272521241a' \
  '=f1db145310b21eb9' '=f7202732488ff730' '=f75c5cbeb0ac4cc1' '=f7e40c2468f9a284' '=fb8eb00b9ce9b83e' '=fc717eb2103e14e5' \
  '=fd0464fee7723558' '=fd24e6ff032e3a1a' '=feda327da06ff95d' > "$D/invisiveis.txt"
set +f
GPU=$(ls -d /sys/class/devfreq/*gpu* 2>/dev/null | head -n 1)
CPU=/sys/devices/system/cpu/cpu0/cpufreq
RODADA=0
FIM=0
LIVRE=1
DUR=86400
while [ "$RODADA" -lt 12 ] && [ "$FIM" -eq 0 ]; do
  RODADA=$((RODADA + 1))
  rm -f "$D/quadros.csv"
  if [ "$LIVRE" -eq 1 ]; then
    tela "South Park: abrindo o jogo, SELECT + START por 2 segundos fecham"
  else
    tela "South Park: medindo o video, rodada $RODADA (lento assim mesmo)"
  fi
  ./ld-linux-aarch64.so.1 --library-path "$L" $PECA ./stickoftruth \
    "--app.root=$D" "--title.game_root=$D/jogo" "--app.log_root=$D/logs" \
    --runtime.title_memory_mb=0 --gpu.driver=r36s --ui.sdl.video_driver=offscreen $AUDIO \
    --ui.fullscreen=false --ui.window_width=640 --ui.window_height=480 --hid.background_input=true \
    --gpu.vulkan.require_fill_mode_non_solid=false --gpu.vulkan.prefer_fill_mode_non_solid=false \
    --gpu.vulkan.dynamic_rendering=false --gpu.vulkan.sparse_shared_memory=false \
    --gpu.vulkan.force_expand_point_sprites_in_vs=true --gpu.vulkan.force_expand_rectangle_lists_in_vs=true \
    --gpu.vulkan.force_convert_quad_lists_to_triangle_lists=true \
    --gpu.xenos.texture_cache_memory_limit_soft=24 --gpu.xenos.texture_cache_memory_limit_hard=128 \
    --gpu.xenos.texture_cache_memory_limit_soft_lifetime=5 --kernel.headless=true \
    "--perf.counters_csv=$D/quadros.csv" "--perf.exit_after_seconds=$DUR" > "$D/saida.txt" 2>&1 &
  P=$!
  rm -f "$D/folga.txt" "$D/memoria.txt" "$D/raiox.txt" "$D/vigia.txt" "$D/memoria-fim.txt" "$D/placa.txt" "$D/placa-tudo.txt" "$D/area.txt" "$D/threads.txt"
  # Guarda o primeiro erro da placa: o sistema so lembra dos ultimos, e eles se repetem aos milhares.
  INICIO=$(cut -d . -f 1 /proc/uptime)
  SEGUE=0
  dmesg -w 2>/dev/null | grep -a --line-buffered -iE 'mali|oom|out of memory|allocation failure' > "$D/placa-tudo.txt" &
  sleep 1
  pgrep -P $$ -x dmesg > /dev/null && SEGUE=1
  # Area temporaria da placa em uso, uma vez por segundo. So le; sem permissao, fica vazio.
  sudo -n sh -c 'while kill -0 "$1" 2>/dev/null; do echo "$(cut -d " " -f 1 /proc/uptime) $(cat /sys/kernel/debug/mali*/ctx/"$1"_*/mem_jit_count /sys/kernel/debug/mali*/ctx/"$1"_*/mem_jit_vm /sys/kernel/debug/mali*/ctx/"$1"_*/mem_jit_phys 2>&1 | tr "\n" " " | cut -c 1-200)"; sleep 1; done' x "$P" > "$D/area.txt" 2>&1 &
  # Carregar um lugar enche a memoria livre com arquivos ja lidos. O sistema entao recolhe memoria, joga fora
  # as areas temporarias da placa e ela cai ao pedir outras. Aqui so os arquivos ja lidos saem, antes disso.
  # Nao muda nenhum ajuste: eles voltam sozinhos quando alguem le de novo.
  sudo -n sh -c 'n=0; k=0; j=0; f=0; menor=999999999
le() { while read -r a b c; do if [ "$a" = "MemFree:" ]; then f=$b; break; fi; done < /proc/meminfo; }
varre() { grep -E "^(pgscan_kswapd|pgscan_direct|slabs_scanned)" /proc/vmstat | tr "\n" " "; }
echo "inicio $(cat /proc/sys/vm/min_free_kbytes) $(varre)"
while kill -0 "$1" 2>/dev/null; do
  le
  [ "$f" -lt "$menor" ] && menor=$f
  k=$((k + 1))
  if [ "$f" -lt 110000 ] && [ "$k" -ge "$j" ]; then
    echo 1 > /proc/sys/vm/drop_caches
    d=$f; le; n=$((n + 1)); j=$((k + 2))
    [ "$((f - d))" -lt 15000 ] && j=$((k + 16))
    [ "$n" -le 40 ] && echo "$(cut -d " " -f 1 /proc/uptime) limpou $n: livre $d -> $f"
  fi
  [ $((k % 4)) -eq 0 ] && echo "$(cut -d " " -f 1 /proc/uptime) m $f $(varre)"
  sleep 0.25
done
echo "fim: limpou $n vezes, menor livre $menor kB $(varre)"' x "$P" > "$D/folga.txt" 2>&1 &
  # Vigia: anota o estado do video da historia e tira o jogo dele se travar.
  [ -f "$B/vigia" ] && ./ld-linux-aarch64.so.1 --library-path "$L" ./vigia "$P" 15 35 > "$D/vigia.txt" 2>&1 &
  T=0
  CLOCK=""
  CLOCKC=""
  MOTIVO="saiu sozinho"
  while kill -0 "$P" 2>/dev/null; do
    sleep 1
    T=$((T + 1))
    M=$(grep MemAvailable /proc/meminfo | tr -dc 0-9)
    if [ $((T % 10)) -eq 5 ]; then
      # Onde esta a memoria: total de cada tipo de bloco do processo, em MB.
      echo "$T s, livre $((M / 1024)) MB: $(awk '/^[0-9a-f]+-[0-9a-f]+ /{n=$6; if(n=="")n="(solto)"; sub(/.*\//,"",n); if(n~/^xenia/)n="jogo"} /^Rss:/{r[n]+=$2} END{for(k in r) if(r[k]>3000) printf "%s=%d ",k,r[k]/1024}' "/proc/$P/smaps" 2>/dev/null)" >> "$D/memoria.txt"
    fi
    if [ "$T" -eq 20 ]; then
      echo "blocos soltos (reservado/na RAM em MB): $(awk '/^[0-9a-f]+-[0-9a-f]+ /{n=$6} /^Size:/{z=$2} /^Rss:/{if(n=="" && $2>2000) printf "%d/%d ",z/1024,$2/1024}' "/proc/$P/smaps" 2>/dev/null)" >> "$D/memoria.txt"
    fi
    [ $((T % 10)) -eq 0 ] && CLOCK="$CLOCK $(cat "$GPU/cur_freq" 2>/dev/null)"
    [ $((T % 10)) -eq 0 ] && CLOCKC="$CLOCKC $(cat "$CPU/scaling_cur_freq" 2>/dev/null)/$(cut -c 1-2 /sys/class/thermal/thermal_zone0/temp 2>/dev/null)"
    # Quem usa os 4 nucleos: tempo de cada thread, duas vezes por minuto. So le.
    if [ $((T % 30)) -eq 12 ]; then
      awk -v t="$T" '/^cpu /{print t, "cpu", $2+$3+$4+$5+$6+$7+$8+$9, $5+$6; exit}' /proc/stat >> "$D/threads.txt"
      awk -v t="$T" '{n=$0; sub(/.*[)] /,"",n); c=$0; sub(/^[0-9]+ [(]/,"",c); sub(/[)] .*/,"",c); gsub(/ /,"_",c); split(n,a," "); print t, "th", $1, c, a[12]+a[13]}' /proc/"$P"/task/*/stat >> "$D/threads.txt" 2>/dev/null
    fi
    # Os ultimos segundos antes de uma queda.
    [ "$M" -lt 90000 ] && [ -f /proc/buddyinfo ] && echo "$T s: disponivel $M kB, $(grep -E 'MemFree|^Cached' /proc/meminfo | tr -s ' ' | tr '\n' ' ')" >> "$D/memoria-fim.txt"
    if [ "$SEGUE" -eq 0 ] && [ ! -s "$D/placa.txt" ]; then
      dmesg 2>/dev/null | grep -a mali | awk -F'[][]' -v i="$INICIO" '$2+0>=i' > "$D/placa.txt"
    fi
    if [ "$M" -lt 30000 ]; then
      # Memoria (30 MB) quase no fim: fecha antes que o aparelho trave.
      MOTIVO="memoria no fim: $M kB"
      FIM=1
      kill -9 "$P" 2>/dev/null
      break
    fi
    if [ "$T" -ge $((DUR + 15)) ]; then
      MOTIVO="passou do tempo"
      FIM=1
      kill "$P" 2>/dev/null
      sleep 5
      kill -9 "$P" 2>/dev/null
      break
    fi
  done
  wait "$P"
  C=$?
  sleep 1
  pkill -P $$ -x dmesg
  [ "$SEGUE" -eq 1 ] && awk -F'[][]' -v i="$INICIO" '$2+0>=i' "$D/placa-tudo.txt" 2>/dev/null | head -n 60 > "$D/placa.txt"
  rm -f "$D/placa-tudo.txt"
  limpa
  # 77: a placa recusou um comando, que sera pulado na proxima rodada.
  [ "$C" -ne 77 ] && FIM=1
  # Se a placa cair na imagem menor, abre de novo uma vez na resolucao antiga.
  if [ "$SP_ESCALA" -eq 3 ] && [ "$C" -ne 0 ] && grep -qa 'placa caiu' "$D/saida.txt"; then
    export SP_ESCALA=4
    FIM=0
    tela "South Park: a placa caiu, abrindo de novo na resolucao antiga..."
  fi
  {
    echo "======== rodada $RODADA: codigo $C, $T s, $MOTIVO, memoria livre $M kB, quadros $(cat "$D/quadros.csv" 2>/dev/null | wc -l)"
    echo "resolucao da proxima rodada: $SP_ESCALA (3 menor, 4 antiga), fim $FIM"
    echo "temperatura: $(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null)"
    echo "clock da placa: $CLOCK"
    echo "processador (kHz/graus): $CLOCKC"
    echo "processador: modo $(cat "$CPU/scaling_governor" 2>/dev/null), maximo $(cat "$CPU/scaling_max_freq" 2>/dev/null), tem $(cat "$CPU/scaling_available_frequencies" 2>/dev/null)"
    cat "$D/desempenho.txt" 2>/dev/null
    echo "modo $(cat "$GPU/governor" 2>/dev/null), maximo $(cat "$GPU/max_freq" 2>/dev/null), tem $(cat "$GPU/available_frequencies" 2>/dev/null)"
    if [ "$RODADA" -eq 1 ] || [ "$FIM" -eq 1 ]; then
      grep -aE '\[r36s\]|\[alivio\]' "$D/saida.txt" | grep -vE 'comeco|texturas: [0-9]|animacoes por conta' | cut -c 1-330 | head -n 600
    else
      grep -aE 'RECUSADO|CULPADO|\] (   | >>)|primeira imagem|rastro' "$D/saida.txt" | head -n 40
    fi
    echo "---- primeiros erros da placa (seguindo: $SEGUE)"
    cat "$D/placa.txt" 2>/dev/null
    echo "---- folga da memoria (hora, m livre, recolhidas pelo sistema)"
    grep -aE 'inicio|limpou|fim:|denied|not found' "$D/folga.txt" 2>/dev/null | cut -c 1-200 | head -n 45
    grep -a ' m ' "$D/folga.txt" 2>/dev/null | awk 'NR%15==1' | tail -n 30 | cut -c 1-160
    grep -a ' m ' "$D/folga.txt" 2>/dev/null | tail -n 12 | cut -c 1-160
    echo "---- area temporaria (hora, areas, reservado, na RAM)"
    awk 'NR%10==1' "$D/area.txt" 2>/dev/null | tail -n 40
    tail -n 12 "$D/area.txt" 2>/dev/null
    dmesg 2>/dev/null | grep -aiE 'DDK version|mali.*r[0-9]+p[0-9]+' | head -n 3
    echo "---- memoria no fim"
    tail -n 40 "$D/memoria-fim.txt" 2>/dev/null
    echo "---- threads (% de um nucleo, em cada trecho de 30 s)"
    awk '$2=="cpu"{if(l!="")print l; l=$1 " s:"; if(u!="")l=l sprintf(" [os 4 nucleos %d%%]",100-100*($4-j)/($3-c+1)); d=(u=="")?0:$1-u; u=$1; c=$3; j=$4} $2=="th"{if(d>0&&($3 in x)){p=($5-x[$3])/d; if(p>=3)l=l sprintf(" %s=%d",$4,p)} x[$3]=$5} END{print l}' "$D/threads.txt" 2>/dev/null | tail -n 40
    echo "---- cenario parado"
    grep -a 'animacoes por conta' "$D/saida.txt" 2>/dev/null | cut -c 1-200 | awk 'NR%3==1' | tail -n 80
    echo "---- memoria comprimida"
    head -n 6 "$D/zram.txt" 2>/dev/null; tail -n 25 "$D/zram.txt" 2>/dev/null
    echo "---- vigia"
    cat "$D/vigia.txt" 2>/dev/null
    echo "---- memoria"
    cat "$D/memoria.txt" 2>/dev/null
    grep -E "MemAvailable|Shmem:|Cached:|Slab:|SwapFree" /proc/meminfo
    dmesg 2>/dev/null | grep -a mali | tail -n 4
  } >> "$R" 2>&1
  # Passou sem recusa: mais uma rodada sem o rastreador, na velocidade real.
  Q=$(cat "$D/quadros.csv" 2>/dev/null | wc -l)
  if [ "$LIVRE" -eq 0 ] && [ "$C" -ne 77 ] && [ "$Q" -gt 20 ] && [ ! -f "$D/rastro/pular.txt" ]; then
    LIVRE=1
    FIM=0
    DUR=150
    unset SP_RASTRO SP_PERFIL
  fi
  sync
  sleep 1
done
{
  echo "---- comeco do crash"
  grep -a -A 32 'crash report' "$D/saida.txt" | grep -av 'end of crash' | head -n 34
  echo "---- travamento e personagem"
  grep -aE 'travado|\[r36s\] T |personagem|carregamento:' "$D/saida.txt" | tail -n 90
  echo "---- fim da ultima rodada"
  grep -av 'no mount covers' "$D/saida.txt" | tail -n 70
  echo "---- FPS a cada 30 quadros (tempo, fps, espera da placa em ms, desenhos, thread de video parada em ms, envios, etapas)"
  awk -F, 'NR==1{for(i=1;i<=NF;i++){if($i=="gpu_submissions")S=i; if($i=="render_passes_begun")G=i}} NR>1 && NF>43{t+=$2; b+=$2; e+=$44; d+=$13; o+=$43; s+=$(S); g+=$(G); k++; if(k==30){printf "%d s: %.1f fps, %d ms, %d, parada %d ms, %d, %d\n", t/1000000, 30000000/b, e/30000, d/30, o/30000, s/30, g/30; b=0; e=0; d=0; o=0; s=0; g=0; k=0}}' "$D/quadros.csv"
  echo "---- quadros"
  head -n 1 "$D/quadros.csv"
  tail -n 5 "$D/quadros.csv"
  echo "---- processador (dois ultimos trechos de 20 s)"
  awk '/^== /{a=b; b=""} {b=b $0 "\n"} END{printf "%s%s", a, b}' "$D/amostra.txt" 2>/dev/null | head -n 700
  echo "---- shaders recusados"
  ls -l "$D/rastro"
  cat "$D/rastro/pular.txt" 2>/dev/null
  echo "---- sistema"
  dmesg 2>/dev/null | grep -aE 'oom|Out of memory|Killed|mali|allocation' | tail -n 25
} >> "$R" 2>&1
sync
tela "South Park: jogo fechado. O relatorio fica em RESULTADO-IMAGEM.txt, na pasta ports."
sleep 5