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

## Editar no Riscplay Studio

No Studio, use **Abrir** → **`build/pong.riscplay.json`** (código C + sprites).
Recompilar exige o GCC RISC-V com suporte a RV32I/ILP32.

## Conteúdo

| Caminho | |
|---|---|
| `jogar.html` | Player offline com o jogo |
| `build/pong.json.prog` | Pacote para o loader da FPGA |
| `build/pong.riscplay.json` | Projeto do Riscplay Studio |
| `game/` | Código C (`main.c`, `sfx.c`, `sfx.h`, `generated_assets.h`) |
| `assets/sprites/` | Sprites em PNG |
