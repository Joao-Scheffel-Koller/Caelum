# Textura nos objetos sem imagem: mapeamento triplanar (branch `final-fixes`)

Implementação realizada com auxílio de IA (ver `prompts.md`, entrada 50).

## O problema

O enunciado pede que **todos** os objetos tenham a cor definida por textura
(imagem ou procedural). Nos aviões havia materiais sem imagem:

| Modelo | Materiais | Com imagem |
|---|---|---|
| Monomotor | 11 | **0** (e o OBJ não tem coordenadas de textura) |
| A320 | 48 | 13 (cabine, portas, metais, assentos de couro ficavam sem) |

Eles caíam numa textura procedural que variava o brilho em só ±2%: na prática,
cor lisa. Além disso, a moldura do para-brisa e o teto da cabine do A320 são a
casca externa do avião, cujas UVs ali caem numa área cinza e lisa da pintura.

## A solução: imagem projetada pelos eixos do modelo

Sem UVs, não há como "colar" uma imagem do jeito comum. O **mapeamento
triplanar** projeta a imagem nos três planos do modelo (YZ, XZ e XY) e mistura
as três amostras pela direção da normal: uma superfície virada para cima usa
quase só a projeção XZ, uma lateral usa YZ ou XY, e as curvas misturam.

```glsl
vec3 w = abs(n);                     // n = normal no espaço do modelo
w = w * w * w * w;                   // mistura mais "dura" perto do eixo dominante
w /= max(w.x + w.y + w.z, 1e-5);
vec3 q = p / detail_tile;            // p = posição no espaço do modelo, em metros
vec3 sampleColor = w.x * texture(detail_texture, q.zy).rgb
                 + w.y * texture(detail_texture, q.xz).rgb
                 + w.z * texture(detail_texture, q.xy).rgb;
```

- **Espaço do modelo**: a textura acompanha o avião (não "escorre" quando ele
  se move) e fica em metros, então **não estica**.
- **Só o detalhe, não a cor**: o resultado é dividido pela média da imagem (o
  menor nível de mipmap), e só a luminância é usada. A imagem acrescenta claro e
  escuro; a cor continua sendo o `Kd` do material (vermelho, azul...).
- Materiais quase pretos recebem um mínimo de 5% de cor, senão nenhuma textura
  apareceria.

## Qual imagem para qual material (`MaterialPolicy.cpp`)

Pelo nome do material, escolhendo imagens que **já estavam no repositório** e
que têm contraste (as quase lisas não mostrariam nada):

| Tipo | Nomes | Imagem | Repetição |
|---|---|---|---|
| Tecido | seat, leather, foam, fabric... | `Fabric_Demin_diffuse.png` (A320) | 0,25 m |
| Piso | floor, carpet | `panel_bumb.png` (A320, placas com emendas) | 1 m |
| Metal | metal, steel, propeller... | `Metal002_Color.jpg` (mapa), fraco | 0,6 m |
| Pintura | exterior, door, red, cyan, white... | `panel_bumb.png` (placas de chapa com emendas finas), fraco | 1,2 m |
| Plástico | o resto (black, dash, panel...) | `leather07_roughness_4k.jpg` (A320, grão) | 0,35 m |
| Casca externa do A320 (com imagem) | exterior | `Metal002_Color.jpg`, fraco | 1,5 m |

A casca externa e o painel superior (`cockpit_above`) já tinham imagem: neles o
detalhe é **multiplicado** sobre a imagem deles, fraco por fora (a pintura da
companhia continua dominante) e visível nas áreas lisas da cabine.

Os materiais do mapa sem imagem (2 de 134) continuam com a procedural antiga.

### Ajustes depois de ver o resultado

- A primeira versão usava o `Metal002` também na pintura: o monomotor ficou com
  aspecto de sujo. A pintura passou a usar as placas com emendas finas, em
  contraste baixo: superfície lisa, só com as juntas das chapas.
- No A320, os materiais sem imagem `white` e `Exterior_white` (asas, motores,
  estabilizador) tinham no `.mtl` um branco azulado forte (`Kd 0.67 0.82 1.0`)
  e ficavam bem mais claros que a fuselagem, que usa a imagem da pintura. O
  `Kd` dos dois passou a `0.33 0.35 0.38`, medido para dar o mesmo tom da
  fuselagem na tela (`data/aircraft/aircraft.mtl`).
- As cores do monomotor (vermelho e azul) são as do `.mtl` original; só o
  detalhe por cima mudou.

## Onde está no código

- `src/render/MaterialPolicy.*`: `SurfaceDetail`, `DetailFor` e a escolha pelo nome.
- `src/render/ModelRenderer.cpp`: carrega a imagem do detalhe e a liga na
  unidade de textura 1.
- `src/render/shaders/shader_fragment.glsl`: `detailFactor` (triplanar).
- `shader_vertex.glsl` e `tree_vertex.glsl`: passam a normal no espaço do modelo
  (`normal_model`).

## Verificação

- `tests/MaterialPolicyTest.cpp`: cada nome real cai no tipo certo, cada tipo
  tem uma imagem que existe em `data/`, e o mapa não é afetado.
- `--texture-check` (A320) e `--texture-check --aircraft=light`: vista nova
  `aircraft-close` (o avião a 8 m), mais `cockpit` e `pilot-front`.

## Limitações

- A triplanar pode mostrar uma emenda suave onde a superfície muda de direção.
- A escolha por nome depende dos nomes dos materiais destes dois modelos.
