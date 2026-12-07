# Árvores 3D como instâncias (branch `final-fixes`)

Implementação realizada com auxílio de IA (ver `prompts.md`, entrada 48).

> **Atualização (branch `trees`, `prompts.md` entrada 51): desligado.** As
> malhas 3D deixavam o jogo pesado, então as árvores voltaram a ser os dois
> retângulos cruzados originais do mapa, desenhados junto com cada chunk e
> balançando pelo `shader_vertex.glsl` (`docs/wind.md`). O `GameScene` não
> chama mais `TreeRenderer::Load`/`Draw`; o código e os arquivos descritos
> abaixo continuam no projeto, e o `ModelRenderer` ainda gera a lista de
> árvores (`MapChunk::trees`), então religar é voltar a chamar `forest.Load`
> e `forest.Draw` e tirar os billboards dos lotes do chunk.

O `SPEC.md` promete árvores como **malhas poligonais complexas** e cita
"várias árvores espalhadas pelo mundo" como **instâncias**. O mapa exportado
pelo OSM2World tinha cada árvore como dois retângulos cruzados com uma imagem
(166 761 árvores, 4 triângulos cada). Agora cada árvore é uma **instância** de
uma de duas malhas 3D, desenhada com a sua própria matriz Model.

## 1. As malhas (`data/trees/`)

Geradas pelo script `data/trees/tools/generate_trees.py` (só biblioteca padrão
do Python; sempre o mesmo resultado):

| Arquivo | O que é | Triângulos |
|---|---|---|
| `broadleaf.obj` | folhosa: tronco e 6 galhos (cilindros afinando) + 56 cartões de folhagem cruzados na copa | 356 |
| `conifer.obj` | conífera: tronco + 10 andares de galhos caídos (2 coroas por andar) | 400 |
| `broadleaf_far.obj`, `conifer_far.obj` | os dois retângulos cruzados originais, para longe | 4 |

Todas são uma **árvore unitária**: base na origem, altura 1, copa de largura 1.

Texturas (`data/trees/textures/`):
- `bark.png`: casca procedural, gerada pelo script (ondas de seno com
  frequências inteiras, para repetir sem emenda em volta do tronco e na altura);
- `broadleaf_foliage.png` e `conifer_branch.png`: recortes das imagens de
  árvore do estilo do OSM2World que já estavam no repositório (domínio
  público/CC0, ver `data/ASSETS.md`).

Os cartões de folhagem usam **normais que apontam para fora da copa**, não para
fora do cartão: a luz de Phong fica arredondada, como numa copa de verdade.

## 2. Do retângulo para a instância (`ModelRenderer.cpp`)

Ao ler cada pedaço do mapa, os triângulos de material `TREE_*` não vão mais
para a GPU. Os dois retângulos cruzados de uma árvore têm o mesmo centro; dele
saem a base, a altura, a largura e o tipo (folhosa ou conífera):

```cpp
if(kind==collision::GeometryKind::Tree) {
    ... tree.base=centro no chão; tree.height=...; tree.width=...;
    if(map) {offset+=3;continue;}   // Drawn by TreeRenderer, not as a billboard.
}
```

As mesmas árvores continuam gerando o volume de colisão (tronco + cone) de
`AppendTreeProxy`, como antes: a colisão não mudou.

## 3. A matriz Model de cada árvore (`TreeField.cpp`)

```cpp
glm::mat4 InstanceMatrix(const Tree& tree) {
    return Matrix_Translate(tree.base.x,tree.base.y,tree.base.z)*   // ③ leva ao lugar no mapa
           Matrix_Rotate_Y(Yaw(tree.base))*                         // ② gira (cada árvore de um jeito)
           Matrix_Scale(tree.width,tree.height,tree.width);         // ① tamanho do retângulo original
}
```

`Yaw` é um hash da posição: árvores vizinhas ficam viradas para lados
diferentes, mas sempre os mesmos em cada execução. As funções de matriz são as
do `matrices.h`.

## 4. Desenho instanciado (`TreeRenderer.cpp`, `tree_vertex.glsl`)

As 166 761 matrizes vão **uma vez** para um buffer da GPU. A malha da árvore é
desenhada com `glDrawArraysInstanced`: os mesmos vértices, uma vez por matriz.
A matriz chega ao shader como atributo de instância:

```cpp
glVertexAttribPointer(location,4,GL_FLOAT,GL_FALSE,sizeof(glm::mat4),...);
glVertexAttribDivisor(location,1);   // avança uma vez por instância, não por vértice
```

```glsl
layout (location = 3) in mat4 instance_model;   // ocupa as locations 3, 4, 5 e 6
...
vec4 world = instance_model * model_coefficients;
```

É exatamente o requisito "duas ou mais Model matrix aplicadas ao mesmo conjunto
de vértices", com 166 mil matrizes.

### Nível de detalhe

Desenhar 166 mil árvores 3D seria pesado. Por isso:
- até **500 m** da câmera: a malha 3D;
- além disso: os dois retângulos originais (de longe não se vê a diferença).

O shader decide **por árvore** (pela distância até o meio dela) e descarta a
outra versão, então uma árvore nunca aparece pela metade nem em dobro. No C++,
as árvores ficam agrupadas em células (200 m para as 3D, 1 km para as de longe):
células fora da tela ou inteiramente do outro lado dos 500 m nem são enviadas.

Medido no ponto mais denso do mapa (cerca de 9 000 árvores 3D dentro de 500 m):
60 FPS (limite do jogo) numa Radeon RX 9060 XT.

### Normais com escala não uniforme

A escala (largura, altura, largura) não é uniforme, então a normal usa a
inversa da transposta da matriz Model. Para `T·R·S` ela é `R·S⁻¹`, calculada
sem `inverse()`:

```glsl
vec3 squared = vec3(dot(c0,c0), dot(c1,c1), dot(c2,c2));   // escala² de cada eixo
normal = vec4(mat3(instance_model) * (normal_coefficients.xyz / squared), 0.0);
```

## 5. Vento

A fórmula é a mesma de antes (`docs/wind.md`), agora em `tree_vertex.glsl`. A
única diferença é a altura usada para dobrar a árvore: antes era a coordenada
`v` da textura do retângulo; agora é o `y` do vértice na árvore unitária (0 na
base, 1 no topo). O shader principal (`shader_vertex.glsl`) não tem mais vento.

## 6. Verificação

- `tests/TreeFieldTest.cpp`: a matriz leva a base e o topo da árvore unitária
  ao lugar certo, a árvore fica de pé, o giro é determinístico, os grupos
  contêm todas as árvores e as distâncias às caixas estão certas.
- `--texture-check` tem as vistas `trees-close` (árvore 3D de perto),
  `trees-park` (3D perto, retângulos longe) e `trees-dense` (a mata mais densa).

## 7. Limitações

- As árvores de longe continuam sendo os retângulos, por desempenho.
- Os cartões de folhagem são recortes de imagem: de muito perto, dá para ver
  que são planos.
- O volume de colisão é o mesmo de antes (tronco + cone), aproximado.
