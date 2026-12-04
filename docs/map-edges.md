# Borda do mapa: recorte da geometria (branch `final-fixes`)

Implementação realizada com auxílio de IA (ver `prompts.md`, entrada 49).

## O problema

O mapa vem de um extrato retangular do OpenStreetMap (`data/rio/chunks/base_terrain.json`),
e o chão de base (`base_terrain.obj`) cobre exatamente esse retângulo:
X de −6,8 a +6,8 km e Z de −9,1 a +9,1 km.

Só que o OpenStreetMap guarda ruas, trilhos e linhas de transmissão como
**linhas inteiras**. Uma rodovia que só cruza a borda do extrato vem completa, e
o OSM2World exporta tudo. Resultado: depois da borda do chão, ruas, trilhos e
torres de energia continuavam "flutuando" no céu, chegando a **26 km** de
distância.

| | Triângulos |
|---|---|
| Totalmente fora do retângulo | 48 039 (21 766 de torres de energia, 6 704 de asfalto, 4 483 de grama, 2 002 de trilho...) |
| Atravessando a borda | 4 200 |
| Total do mapa | 3 997 691 |

## A solução: recortar ao carregar

`GameScene::Load` carrega primeiro o chão de base e usa o retângulo dele como
**limite do mapa**. Cada triângulo dos pedaços do mapa passa por
`mapclip::ClipTriangle` (`src/render/MapClip.cpp`) antes de ir para a GPU e
para o mundo de colisão:

- **dentro**: fica como está;
- **totalmente fora**: é descartado;
- **atravessando a borda**: é **recortado** exatamente nela.

O recorte é o algoritmo de **Sutherland–Hodgman**. Cada lado do retângulo é um
plano vertical; o polígono é recortado por um plano de cada vez:

```cpp
// Para cada aresta (atual -> próximo) do polígono:
if(dc<=0)result.push_back(current);                 // o vértice atual está dentro: fica
if((dc<0&&dn>0)||(dc>0&&dn<0))                       // a aresta cruza o plano
    result.push_back(Lerp(current,next,dc/(dc-dn)));  // entra o ponto de cruzamento
```

`dc` e `dn` são as distâncias (com sinal) dos dois vértices ao plano. No ponto
de cruzamento, posição, normal e coordenada de textura são **interpoladas**,
então a textura não estica nem desliza no corte. Depois dos 4 planos, o
polígono (convexo, até 7 vértices) vira um leque de triângulos.

**Árvores** não são recortadas (uma árvore pela metade ficaria estranha): cada
uma entra ou sai inteira, pelo centro.

## Efeitos

- Os 48 pedaços do mapa que estavam inteiramente fora não são mais carregados
  (126 → 78), e saíram 322 árvores fora da borda.
- A colisão usa os mesmos triângulos recortados: não há mais obstáculos
  invisíveis fora do chão.
- Os limites de cada pedaço são calculados depois do recorte, então o descarte
  por frustum também ficou mais justo.

## Verificação

- `tests/MapClipTest.cpp`: triângulo dentro fica igual, fora some, cruzando a
  borda vira só a parte de dentro (com a área certa e a UV interpolada no
  corte), e um triângulo que cruza um canto é cortado por dois planos.
- `--texture-check` tem as vistas `edge-west` e `edge-south`, voltadas para a
  borda do mapa.
- `--collision-check` e `--mission-check` continuam passando.

## Limitações

- O mapa continua terminando numa borda reta: depois dela, só o céu (e a
  neblina a partir de 8 km esconde a maior parte disso).
- Uma torre de energia exatamente na borda pode aparecer cortada.
