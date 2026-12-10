## Caelum

Este repositório é um jogo de simulação de voo em C++ com OpenGL (sem motor gráfico), chamado Caelum, no mapa real do Rio de Janeiro (dados do OpenStreetMap). Ele foi baseado no "GeoFS", um simulador de aviação multiplayer com imagens de satélite. No nosso jogo o seu objetivo é pilotar uma aeronave, um avião comercial A320 ou um monomotor, do aeroporto Santos Dumont até pousar de forma segura no aeroporto Galeão.
Para isso, é possível controlar o avião com o teclado para a potência e mouse como manche. Além disso, o jogo dispõe de três câmeras, uma look-at no avião, uma do piloto e uma livre (God mode).

### Imagens do Jogo

![Imagem 1](images/readme/image1.png)
- Imagem 1: Foto do Menu do jogo.

![Imagem 2](images/readme/image2.png)
- Imagem 2: Foto do avião A320.

![Imagem 3](images/readme/image3.png)
- Imagem 3: Foto do avião A320 chegando ao aeroporto Galeão.

![Imagem 4](images/readme/image4.png)
- Imagem 4: Foto do avião monomotor. 

### Funcionalidades Extras

Foram implementadas como funcionalidades extras uma interface gráfica e instrumentos de navegação sobre a tela. A interface gráfica aparece como um menu inicial (representado na imagem 1), tela de carregamento, menu de pausa, desenhados na tela com OpenGL e shaders próprios, sem bibliotecas externas de interface. É possível trocar de aeronave e ver os controles tanto no menu incial como no menu de pausa. São 5 instrumentos de navegação dinâmicos, velocidade, altitude, potência do motor, bússola e horizonte artificial (representados nas imagens 2 e 3).  

### Contribuições da Dupla

#### João Koller

- Base inicial de código (massa, sustentação, arrasto, gravidade e contato com o chão), sem IA
- Câmera look-at
- Controles de orientação do avião (mouse como manche).
- Implementação da física de voo, decolagem e pouso com ajustes de jogabilidade (tolerância de tail strike e pouso, direção no solo e manche mais suaves).
- Correções do z-fighting e texto borrado (nos menus e no hud)
- Animação de Vento nas árvores.
- Animação de hélice.
- Introdução de modelos tridimensionais de comandantes e chanfro dos assentos para não atravessarem a janela.
- Ajustes para deixar o jogo mais leve: introdução de neblina, redução de far-plane e corte por distância das árvores.

####  Vítor Feijó

- Menu
- Integração dos assets do A320, monomotor e mapa do Rio de Janeiro
- Renderização
- Câmeras cockpit e livre
- Curvas de Bézier e avião de tráfego
- HUD e instrumentos 
- Colisões
- Missão Santos Dumont -> Galeão
- Luzes das aeronaves e iluminação Phong

### Uso de Ferramentas de IA

Foram utilizadas as ferramentas OpenAI Codex (implementação), Claude Code (implementação) e Copilot dentro do VS Code (para dúvidas pontuais) neste trabalho. A dupla escreveu o SPEC.md, a física inicial e o README.md e usou a IA como revisora de erros após a escrita do código/texto. Praticamente todas as funcionalidades e documentação tiveram auxílio direto da IA no código. A IA acelerou muito na implementação de código do trabalho, mas ela nem sempre acerta de primeira, como na hélice do avião monomotor que girava no eixo errado na versão inicial.

### Manual de Utilização

#### Menu

| Ação | Controle |
| --- | --- |
| Escolher opção | mouse, ou setas / Tab |
| Confirmar | clique ou Enter |
| Voltar | Esc |

#### Pilotagem

| Ação | Controle |
| --- | --- |
| Manche | posição do mouse |
| No ar | para os lados inclina o avião; abaixo do centro sobe o nariz, acima desce |
| No chão | para os lados esterça a roda do nariz |
| Potência | "W" aumenta, "S" diminui |
| Flaps | "F7" abaixa, "F6" recolhe |
| Freio das rodas | segurar "." |
| Reiniciar o voo / após acidente | Enter |

#### Câmeras

| Ação | Controle |
| --- | --- |
| Trocar de câmera | "C" cockpit, "L" externa, "F" livre |
| Olhar / orbitar | botão direito segurado + mover o mouse |
| Distância (câmera externa) | Scroll do mouse |
| Restaurar | "Home" |
| Câmera livre | "W" "A" "S" "D" mover, "Q"/"E" descer/subir, "Shift" acelerar |
| Aumentar a velocidade (na câmera livre) | Scroll do mouse |
| Cockpit | setas movem a cabeça, Page Up/Page Down sobem/descem os olhos |
| Projeção  | P perspectiva, O ortográfica (fora do cockpit) |

#### Outros

| Ação | Controle |
| --- | --- |
| Pausa (trocar avião, retomar, sair) | Esc |
| Mostrar/ocultar informações e instrumentos | H |
| Mostrar volumes de colisão | B |
| Marcador 3D do aeroporto de destino | M |
| Recarregar shaders (desenvolvimento) | R |

#### Objetivo

- decolar do Santos Dumont, chegar ao Galeão, pousar e parar alinhado abaixo de 18 km/h por 2 s

### Compilação e Execução no Windows

É necessário instalar o GCC, o CMake e o Ninja.

#### Como Instalar Dependências

```
winget install MSYS2.MSYS2
```
E, dentro do terminal MSYS2 UCRT64:
```
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
```

#### Compilação

Dentro do terminal MSYS2 UCRT64, na pasta do projeto:
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

#### Execução

```
cd bin/Release
./main.exe
```

### Compilação e Execução no Linux

#### Como Instalar Dependências

```
sudo apt-get install build-essential cmake libgl1-mesa-dev libx11-dev libxrandr-dev \
     libxinerama-dev libxcursor-dev libxcb1-dev libxext-dev \
     libxrender-dev libxfixes-dev libxau-dev libxdmcp-dev
```

#### Compilação

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

#### Execução

```
cd bin/Linux
./main
```

### Arquivos Extras

Não há arquivos extras para baixar. Tudo o que é necessário para rodar o jogo está no repositório do GitHub.
O repositório, porém, tem cerca de 650 MB.

#### Assets de Terceiros

| Asset | Autor / Origem | Licença |
| --- | --- | --- |
| Airbus A320-200 | "A320-200 with cockpit (ver VIII)", TonyWony (Sketchfab) | CC BY 4.0 |
| Monomotor | "Low Poly Airplane", MagicGames (itch.io) | CC BY 4.0 |
| Piloto | "Low-poly PSX Pilot flying a plane", Jungle Jim (Sketchfab) | CC BY 4.0 |
| Mapa do Rio | Dados do OpenStreetMap, convertidos pelo OSM2World | ODbL (dados) / CC0 (texturas do estilo) |
| Árvores 3D | Geradas por script assistido por IA, com folhagem recortada das texturas do OSM2World | --- |


![Imagem 5](images/spec/image1.png)
- Imagem 5: Imagem ilustrativa do GeoFS. Utilizada também no SPEC.md.