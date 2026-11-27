# Pong Riscplay

Pong com poderes para o Riscplay (CPU DRV32 / RV32I).

## Jogar no computador

Baixe o repositório (**Code → Download ZIP** ou `git clone`) e abra **`jogar.html`** no navegador.
Não precisa instalar nada nem ter internet. Clique na tela do jogo e em **Ativar som**.

| | Teclado | Controle PS2 |
|---|---|---|
| P1 sobe / desce | W / S | Direcional ↑ / ↓ |
| P2 sobe / desce | ↑ / ↓ | Triângulo / X |
| Iniciar / voltar ao título | Espaço, Enter ou Z | X |

O P2 é controlado pela CPU até alguém usar o "cima" do P2. Vence quem fizer 5 pontos.
A caixa **?** dá um poder a quem rebateu a bola por último: acelerar a bola, aumentar a própria
raquete, diminuir a do adversário, congelar o adversário ou inverter os controles dele.

## Rodar no dispositivo (FPGA)

Carregue **`build/pong.json.prog`** pelo loader do Riscplay. O arquivo contém o firmware e todos os sprites.

## Música (FamiStudio)

As músicas "Titulo" e "Partida" estão em **`music/pong.txt`**, um projeto no formato
FamiStudio Text. Melodia no Square1, baixo no Triangle e bateria no Noise; o Square2 fica
livre para os efeitos sonoros do jogo.

1. No FamiStudio, abra `music/pong.txt` (Arquivo → Abrir). Se aparecer erro de versão, troque o
   `Version="4.4.0"` da primeira linha pela versão do seu FamiStudio (só maior.menor, ex.: `4.3.0`).
2. Edite e exporte de novo em **Arquivo → Exportar → FamiStudio Text**, por cima de `music/pong.txt`.
3. Converta para C: `python3 tools/famistudio2riscplay.py music/pong.txt game/music.h` e recompile.

Na conversão, 1 unidade de tempo do Riscplay = 1 quadro do FamiStudio (1/60 s). Os envelopes dos
instrumentos não são reproduzidos; o Triangle soa uma oitava abaixo da nota escrita, como no NES.

## Editar no Riscplay Studio

No Studio, use **Abrir** → **`build/pong.riscplay.json`** (código C + sprites).
Recompilar exige o GCC RISC-V com suporte a RV32I/ILP32.

## Conteúdo

| Caminho | |
|---|---|
| `jogar.html` | Player offline com o jogo |
| `build/pong.json.prog` | Pacote para o loader da FPGA |
| `build/pong.riscplay.json` | Projeto do Riscplay Studio |
| `game/` | Código C (`main.c`, `sfx.c`, `sfx.h`, `music.h`, `generated_assets.h`) |
| `music/pong.txt` | Músicas no formato FamiStudio Text |
| `tools/famistudio2riscplay.py` | Conversor FamiStudio Text → `game/music.h` |
| `assets/sprites/` | Sprites em PNG |
