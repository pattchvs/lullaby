# Do Harmony ao Synfig: como recriar cada ferramenta que falta

Versão de 6 de dezembro de 2026

## Como ler este guia

Cada ferramenta que o Harmony tem e o Synfig não tem aparece aqui em quatro partes: o que ela faz no Harmony, como ela funciona por dentro, como chegar perto disso no Synfig hoje e como ela poderia ser criada para o Synfig. Para criar, há três caminhos, do mais barato ao mais caro.

| Caminho | O que é | Bom para | Limite |
| --- | --- | --- | --- |
| A. Contornar | Montar o efeito com o que o Synfig já tem: conversores (expressões ligadas a parâmetros), valores exportados na Library, camadas Switch, Duplicate, Time Loop, Skeleton | Começar hoje, sem programar | Fica manual e frágil em cenas grandes |
| B. Plugin Python | Script que recebe o arquivo .sif (XML), altera e devolve | Geradores, importadores, exportadores, automação em lote | Não tem interface própria nem roda em tempo real: o Synfig salva, fecha, roda o script e reabre |
| C. Módulo ou mudança no core (C++) | Nova camada, conversor (valuenode), importador ou painel no código do Synfig | Ferramentas interativas e de desempenho | Exige compilar o Synfig e, para entrar na versão oficial, aceitação do projeto |

Como o Synfig é montado, em resumo:

- **Formato .sif:** é um XML que descreve o canvas e suas camadas; o .sifz é o mesmo arquivo comprimido em gzip. Tudo que um plugin faz é ler e reescrever esse XML.
- **Plugins:** cada plugin é uma pasta com um script Python 3 e um plugin.xml. O script recebe o .sif como primeiro argumento e o modifica. Desde a 1.5.0 também existem plugins de importação e exportação no menu Arquivo. A biblioteca Python sangfroid lê .sif, .sifz e .sfg, mas o autor avisa que ainda não está pronta para uso geral.
- **Core:** o synfig-core é o motor, independente da interface. Em synfig-core/src/modules ficam os módulos, e cada um pode adicionar importadores, exportadores, tipos de camada ou valuenodes (os conversores).
- **Camadas:** cada camada recebe o resultado das camadas de baixo (o contexto), modifica e entrega para a de cima. Isso é uma pilha linear, e é a razão de o Synfig não ter um gráfico de nós.
- **Interface:** o synfig-studio é em GTK (gtkmm). Ferramentas novas de canvas (como as de desenho) e painéis novos ficam aqui.

Versões de referência: Harmony 25 Premium; Synfig 1.4.5 (estável) e 1.5.5 (desenvolvimento, março de 2026).

## Rigging

O rigging é a área em que o Synfig está mais perto do Harmony. Ele já tem esqueleto, ossos que deformam vetor e bitmap e conversores ligados a parâmetros. O que falta é automação e uma interface para o animador, e quase tudo dá para fazer com plugins.

### 1. Deformadores (curva, envelope, Free Form)

**No Harmony:** deformadores ficam entre o desenho e a câmera e entortam o desenho sem mexer nos vetores originais. O de curva dobra ao longo de uma cadeia de Béziers (braço de borracha). O de envelope envolve a forma num contorno editável. O Free Form põe uma malha de pontos por cima para animar estampas e dobras de roupa.

**Como funciona por dentro:** cada deformador é uma função que leva um ponto do desenho em repouso para um ponto deformado. Por exemplo, o de curva calcula para cada ponto o parâmetro t mais próximo na curva de repouso e o reposiciona na curva animada, mantendo a distância perpendicular. Depois o desenho é renderizado já deformado.

**No Synfig hoje:**

- Ligar os vértices da spline aos ossos (Bone Influence). Isso já é um deformador de ossos para vetor, e não perde qualidade.
- Usar a camada Skeleton Deformation para bitmaps, que deforma a imagem por uma grade presa aos ossos.
- Usar Curve Warp, Noise Distort, Twirl e Perspective para casos pontuais. O Curve Warp é lento e instável.
- Testar o plugin Free-form deform de yoyobuae (repositório yoyobuae/synfig-plugins), que é antigo e precisa ser testado na versão atual.

**Como criar:**

- **Plugin (caminho B), deformador de envelope e Free Form:** o usuário cria uma spline "envelope" ou uma grade de pontos com nome especial. O plugin calcula, para cada vértice das formas dentro do grupo, as coordenadas relativas à grade (interpolação bilinear na célula da grade) e troca cada vértice por um conversor Composite cujas coordenadas são expressões que dependem dos pontos da grade. Animar a grade passa a deformar tudo, sem plugin rodando a cada quadro.
- **Camada nova (caminho C), Curve Deformer:** uma camada de transformação em synfig-core/src/modules (como a Twirl) com dois parâmetros de spline, repouso e animada, que implementa a função de transformação de pontos. Precisa ser escrita para o motor de render atual (Cobra), que é o que o Curve Warp não tem.

### 2. Master Controllers

**No Harmony:** um controle visual (slider, ponto numa grade 2D, ponto numa grade de poses) que interpola várias poses salvas de uma vez. Arrastar o ponto entre "olhar esquerda" e "olhar cima" mistura tudo o que muda nessas poses: desenhos, posições, deformadores.

**Como funciona por dentro:** cada pose é um conjunto de valores de parâmetros. O controle produz pesos (por exemplo, interpolação bilinear numa grade 2D ou baricêntrica entre poses) e cada parâmetro vira a soma ponderada das poses.

**No Synfig hoje:**

- [Controller Plugin](https://github.com/veermetri05/controller-plugin), de Veer Metri, em domínio público. Cria joysticks (5 poses: normal, direita, esquerda, cima, baixo) e sliders (2 poses) a partir de grupos nomeados joystick\_nome ou slider\_nome. Cada parâmetro precisa ter waypoints para cada pose. Também tem uma variante que troca o item ativo de uma camada Switch.
- Técnica de tabela por tempo: animar as poses em instantes diferentes, embrulhar o valor num conversor Time Loop com duração e local\_time em 0 e ligar o link\_time ao controle. O Time Loop vira uma consulta "valor naquele tempo", e o controle escolhe a pose. Serve para correções de forma estilo Smart Bones, sem motor de deformação novo.

**Como criar (falta no plugin):** grade de poses com mais de 5 pontos (interpolação bilinear numa grade N×M); um painel de controles fora do canvas; e ligar o controle a ossos e à camada Switch ao mesmo tempo. O mais realista é estender o Controller Plugin. Um painel de verdade só existe no caminho C, como painel GTK do synfig-studio.

### 3. Inverse Kinematics (IK)

**No Harmony:** arrastar a mão e o cotovelo e o ombro se ajustam sozinhos, com limites de ângulo e pinos que travam pontos.

**Como funciona por dentro:** para dois ossos (braço e perna) há solução exata pela lei dos cossenos: com os comprimentos L1 e L2 e a distância d até o alvo, o ângulo do cotovelo é acos((L1² + L2² − d²) / (2·L1·L2)) e o do ombro vem do ângulo até o alvo mais um ajuste. Para cadeias longas usa-se um algoritmo iterativo, como FABRIK ou CCD.

**No Synfig hoje:** não há IK oficial. O usuário zainal publicou no fórum um plugin de IK (fevereiro de 2025, com vídeo) e depois um conversor "IK Angle" em C++ (agosto de 2026), enviado como pull request que pode não ser aceito.

**Como criar:**

- **Sem programar (dois ossos):** dá para montar a lei dos cossenos com conversores existentes: Vector Length e Vector Angle sobre (alvo − ombro), mais expressões. Fica trabalhoso, mas funciona em tempo real.
- **Conversor C++ (caminho C), o melhor:** um valuenode "IK 2 ossos" com entradas ombro, alvo, L1, L2 e direção da dobra, que devolve os dois ângulos. Ligado ao ângulo dos ossos, o animador só move o alvo. É o que o IK Angle propõe.
- **Cadeias longas:** um conversor FABRIK com lista de ossos, limites de ângulo e peso de mistura IK/FK.

### 4. Constraints

**No Harmony:** prender um objeto a outro (segurar um copo), apontar para um alvo (olhos que seguem algo), copiar transformação.

**No Synfig hoje:** quase tudo é possível com conversores:

- **Prender a um osso:** o Bone Link.
- **Apontar para um alvo:** Vector Angle sobre (alvo − origem) com Subtract.
- **Copiar:** ligar ou exportar o mesmo valor (Link e Library).

O que falta é ligar e desligar o constraint no meio da cena (o copo passa de uma mão para a outra).

**Como criar:** um plugin "Parent switch" que cria um conversor Switch (ou Linear de mistura) entre dois Bone Links e expõe um peso animável de 0 a 1. Para não dar pulo na troca, o plugin grava a posição no mundo no momento da troca e compensa o deslocamento.

### 5. Breakdown Assistant

**No Harmony:** escolhe-se um quadro entre duas poses-chave e uma porcentagem (incluindo menos de 0% e mais de 100% para antecipação e overshoot), e ele cria a pose intermediária.

**Como funciona por dentro:** para cada parâmetro animado, valor = anterior + p × (seguinte − anterior). Ângulos interpolam pelo caminho curto e cores no espaço linear.

**No Synfig hoje:** não existe. A interpolação automática entre keyframes faz só o caso p = proporcional ao tempo.

**Como criar:**

- **Plugin (caminho B):** lê os waypoints vizinhos ao tempo atual em todos os parâmetros do grupo selecionado e insere waypoints com o valor misturado. Como plugins ainda não têm interface, a porcentagem e o quadro vão no nome do grupo (por exemplo, bd\_33\_f12) ou num arquivo de configuração ao lado da cena.
- **Ação no core (caminho C):** um botão "Inserir breakdown" no painel Keyframes com um slider de porcentagem e pré-visualização, que é como o Harmony faz.

## Animação

O Synfig já faz metade do lip sync. As peças que faltam são a análise de áudio dentro do programa, uma Xsheet e ferramentas de animação desenhada. As duas primeiras dá para fazer com plugins de importação, que existem desde a 1.5.0.

### 6. Lip sync automático

**No Harmony:** você escolhe a camada de boca e o som, e ele analisa o áudio e coloca automaticamente os desenhos de boca (A, B, C, D, E, F, G e X) nos quadros certos.

**Como funciona por dentro:** o áudio é analisado (reconhecimento de fonemas ou de energia e frequência), cada trecho vira uma letra, e cada letra vira a troca de desenho da boca naquele quadro.

**No Synfig hoje:** é semiautomático, e funciona bem.

1. Rodar o [Rhubarb Lip Sync](https://github.com/DanielSWolf/rhubarb-lip-sync) fora do Synfig, que gera um .tsv a partir do .wav (por exemplo `rhubarb fala.wav -f tsv --datFrameRate 24 -o fala.tsv`).
2. Importar o .tsv no Synfig 1.5 (Arquivo > Importar). Ele cria uma camada Switch Group já animada.
3. Colocar dentro dela as bocas com os nomes A, B, C, D, E, F, G, H e X.
4. Importar o .wav para ouvir.

Na versão estável 1.4 só existe a importação do .pgo do Papagayo.

**Como criar (o que falta):**

- **Plugin de importação "áudio para lip sync" (caminho B):** registrado para .wav e .ogg. Ele chama o executável do Rhubarb por subprocess com o FPS da cena e escreve no .sif a Switch Group, as bocas vazias com os nomes certos e a camada de som, tudo de uma vez. É um clique em vez de quatro passos.
- **Diálogo com vários personagens:** cada fala é importada num grupo com Time Offset, para a boca começar no quadro da fala e não no quadro 0. Isso resolve a queixa do fórum de que dois arquivos importados começam juntos.
- **Mapeamento:** um arquivo de configuração que traduz as letras do Rhubarb para os nomes de boca do seu rig, para reaproveitar o mesmo personagem em todas as cenas.

### 7. Xsheet (folha de exposição)

**No Harmony:** uma planilha em que cada coluna é um elemento (boca, olhos, corpo) e cada linha é um quadro. A célula diz qual desenho está exposto, e um desenho repetido em várias linhas é um "hold". É o jeito clássico de cronometrar animação e de passar a cena entre animadores.

**Como funciona por dentro:** cada coluna é uma lista de (quadro, nome do desenho) com troca sem interpolação.

**No Synfig hoje:** a mesma informação existe, escondida. Uma Switch Group com o parâmetro Active Layer Name animado em interpolação Constant é uma coluna de Xsheet. Só não há uma tela que mostre isso como planilha.

**Como criar:**

- **Ida e volta por planilha (caminho B), rápido:** um plugin de exportação gera um CSV com uma coluna por Switch Group e uma linha por quadro. Um plugin de importação lê o CSV editado e reescreve os waypoints. Dá para cronometrar no LibreOffice ou no Google Sheets.
- **Painel Xsheet (caminho C), o certo:** um painel GTK no synfig-studio, como o Timetrack, que lista as Switch Groups como colunas e os quadros como linhas. Teria edição de célula, arrastar para estender o hold, e seleção de bloco para copiar e colar timing. Por baixo, cada edição vira uma ação que já existe (mudar o waypoint), então desfazer funciona.

### 8. Shift & Trace e onion skin avançado

**No Harmony:** o Shift & Trace move e gira temporariamente o desenho de referência (o quadro anterior) para o animador desenhar o intermediário por cima, sem mudar a referência de verdade. O onion skin avançado pinta o passado e o futuro de cores diferentes, com opacidade caindo por distância e opção de mostrar só o contorno.

**No Synfig hoje:** existe onion skin, com escolha entre keyframes e quadros desde a 1.5.1. Para Shift & Trace, o contorno é manual:

1. Copiar o desenho de referência para um grupo.
2. Baixar a opacidade e posicionar à mão.
3. Excluir o grupo do render.

**Como criar:**

- **Onion skin (caminho C):** mudar o renderizador da área de trabalho do synfig-studio para aplicar tinta de cor (vermelho para o passado, verde para o futuro), curva de opacidade e um modo "só contorno" nas cópias de onion. Isso não muda o motor de render, só a pré-visualização.
- **Shift & Trace (caminho C):** uma ferramenta de canvas que guarda uma transformação temporária por camada de referência, aplicada só no onion skin, com alças de mover e girar e um botão de resetar. Como fica fora do documento, não vai para o arquivo nem para o render.
- **Versão plugin, limitada:** um plugin que cria o grupo de referência já excluído do render e com 30% de opacidade, a partir das camadas selecionadas. Não é interativo, mas economiza os passos.

## Desenho

A maior diferença entre os dois programas está no desenho, e ela vem do projeto do Synfig: segundo a própria documentação, ele não foi feito para desenhar quadro a quadro. A paleta vinculada dá para resolver já, com a Library. O bitmap e o lápis texturizado exigem código no core.

### 9. Desenho bitmap

**No Harmony:** camadas bitmap com pincéis de pintura, misturadas com vetor no mesmo desenho, e cada quadro é um desenho novo na mesma camada.

**No Synfig hoje:**

- O Brush Tool pinta com pincéis no formato do MyPaint numa camada de imagem importada. Ainda é marcado como em desenvolvimento.
- Para animação bitmap, o caminho prático é desenhar no Krita e importar a sequência de imagens. Desde a 1.5.0, a importação detecta quadros repetidos e não cria waypoints a mais.

**Como criar:**

- **Plugin (caminho B), "quadro bitmap novo":** cria uma Switch Group de imagens e, a cada execução, acrescenta uma imagem PNG transparente do tamanho do canvas para o quadro atual, já ligada na troca. Com o Brush Tool, vira um fluxo de animação quadro a quadro.
- **Camada "Raster Animation" (caminho C), o certo:** uma camada nova que guarda um quadro bitmap por tempo, dentro do container .sfg (que é zip). Ela cria o quadro sozinha quando o animador pinta num tempo vazio, mantém o hold até o próximo quadro e conversa com o onion skin. Usa a libmypaint, que o Synfig já tem.

### 10. Pincéis texturizados, lápis de espessura variável e importação .abr

**No Harmony:** linhas de lápis vetoriais com textura e espessura variável ao longo do traço, pincéis vetoriais texturizados e importação de pincéis do Photoshop.

**Como funciona por dentro:** o traço continua sendo uma curva. Na hora de renderizar, a textura é carimbada ao longo dela (stamping), com espaçamento, rotação e tamanho vindos da pressão.

**No Synfig hoje:**

- A espessura variável já existe: o Draw Tool grava a pressão da mesa como pontos de largura na Advanced Outline, e a Width Tool edita depois.
- A textura dá para simular: num grupo, coloque a linha e, acima dela, uma imagem de textura (papel, giz) com blend method Onto. A textura só aparece onde há linha.

**Como criar:**

- **Plugin (caminho B):** aplica o truque da textura automaticamente nas linhas selecionadas, com uma textura escolhida numa pasta.
- **Camada "Textured Outline" (caminho C):** uma variação da Advanced Outline que renderiza carimbando uma imagem de ponta ao longo da curva. Parâmetros: espaçamento, variação aleatória (com semente fixa, para não tremer entre quadros), rotação pela tangente e tamanho pelos pontos de largura.
- **.abr:** o formato é binário e mal documentado, e o próprio Harmony avisa que os pincéis importados podem não se comportar igual. Vale mais converter os .abr para imagens de ponta com ferramentas externas e usar na camada acima.

### 11. Paleta vinculada (ink & paint)

**No Harmony:** cada preenchimento guarda um identificador de cor da paleta, não a cor. Mudar a cor na paleta muda todos os desenhos de uma vez. Um personagem pode ter várias paletas (dia, noite, roupa alternativa) trocadas sem repintar.

**No Synfig hoje:** dá para fazer. Exporte cada cor como um valor na Library (por exemplo, "pele", "cabelo") e ligue a cor de todas as regiões e linhas a esse valor. Mudar o valor exportado recolore tudo. O painel Palette do Synfig só guarda amostras e não liga nada.

**Como criar:**

- **Plugin "Vincular paleta" (caminho B):** lê uma paleta (.gpl do GIMP ou a do Synfig), exporta um valor por cor e troca toda cor igual na cena por um link para o valor. Uma tolerância de cor resolve tons quase iguais.
- **Plugin "Trocar paleta":** reescreve os valores exportados com as cores de outra paleta (noite, sombra), sem tocar nos desenhos.
- **Troca animada (caminho A):** se a cor exportada for um conversor Switch ou Linear entre duas paletas, a troca de dia para noite pode até ser animada no tempo.

### 12. Escaneamento e vetorização

**No Harmony:** escanear papel em lote, limpar (threshold, remover sujeira), vetorizar e pintar, mantendo a linha do lápis.

**No Synfig hoje:** desde a 1.4.0 existe um vetorizador, trazido do OpenToonz, que transforma uma imagem em contornos. A limpeza e o lote não existem.

**Como criar:**

- **Plugin de importação em lote (caminho B):** recebe uma pasta de scans, limpa cada imagem com OpenCV (escala de cinza, threshold adaptativo, remoção de pontos pequenos, alinhamento pelos furos do papel), vetoriza com potrace ou centerline e monta uma Switch Group com um quadro por scan.
- **Ou:** reaproveitar o vetorizador interno chamando o Synfig pela linha de comando, depois da limpeza.

## Câmera, compositing e efeitos

Câmera multiplano e partículas dá para montar hoje com grupos e conversores, e um plugin deixa isso confortável. Um Node View de compositing exigiria reescrever o renderizador. O melhor caminho é compor fora, no Natron, que é open source.

### 13. Node View

**No Harmony:** o rig e os efeitos são um gráfico de nós. Desenhos, pegs (transformações), deformadores, efeitos e composites são ligados por fios. Um mesmo desenho pode alimentar dois efeitos diferentes, e um efeito pode receber vários desenhos.

**Como funciona por dentro:** é um grafo dirigido sem ciclos, avaliado da câmera para trás.

**No Synfig hoje:** a renderização é uma pilha. Cada camada só enxerga o resultado das que estão embaixo, por isso não há nós. Mas existe outro grafo, o dos valores: conversores ligados e valores exportados formam uma rede que hoje só aparece como árvore no painel Params.

**Como criar:**

- **Painel de grafo de valores (caminho C), viável:** mostrar os conversores e links como nós e fios, com edição (ligar, desligar, trocar o tipo de conversor). Isso dá ao rigger a visão do Node View do Harmony para a parte de rig, sem mexer no renderizador.
- **Compositing por nós, de outro jeito:** renderizar do Synfig camadas ou grupos separados (personagem, cenário, sombras) como sequências PNG ou EXR e compor no [Natron](https://natrongithub.github.io/) ou no compositor do Blender. Para cenas pesadas, é assim que a maioria dos pipelines open source faz.
- **Não recomendado:** trocar a pilha por um grafo no core. Mudaria o formato do arquivo e o motor de render inteiro.

### 14. Câmera e multiplano

**No Harmony:** uma câmera de verdade, que se move, gira e dá zoom, e as camadas ficam a profundidades diferentes no eixo Z. Assim o cenário de fundo anda menos que o da frente (paralaxe), e há uma vista de cima para posicionar os planos.

**Como funciona por dentro:** com projeção em perspectiva, cada plano a uma profundidade z se desloca e escala pelo fator f / (z − z\_câmera). Mover a câmera de dx desloca cada plano de −dx × f / (z − z\_câmera).

**No Synfig hoje:** não há câmera. O jeito usado no fórum é um template de câmera: a cena inteira fica dentro de um grupo, e a transformação desse grupo é animada ao contrário (mover a câmera para a direita é mover o mundo para a esquerda). Para paralaxe, cada plano fica no seu grupo, e o deslocamento é ligado ao do grupo da câmera com um conversor Scale (fator 0,2 para o fundo, 1 para o meio, 1,3 para a frente).

**Como criar:**

- **Plugin "Camera rig" (caminho B):** gera tudo isso a partir de grupos nomeados (plano\_fundo\_z10, plano\_meio\_z5 e assim por diante). Ele cria um retângulo de câmera com posição, zoom e rotação, liga cada plano com o fator calculado pela fórmula acima e coloca o retângulo como guia excluída do render.
- **Câmera no core (caminho C):** um objeto de câmera na raiz, cuja transformação define a região de render no lugar das dimensões fixas do canvas. É mudança grande no render, mas é o que permitiria uma vista de cima e enquadramento de verdade.

### 15. Partículas

**No Harmony:** emissores com taxa, velocidade, gravidade, vento, tempo de vida e variação aleatória, para chuva, poeira, faíscas e fumaça. Cada partícula pode ser um desenho seu.

**No Synfig hoje:**

- A camada Duplicate repete o que está dentro dela N vezes com um índice. Combinada com o conversor Random (semente ligada ao índice) e expressões de tempo, gera chuva e neve procedurais.
- A camada Plant faz ramos e partículas simples.
- Templates da comunidade.

**Como criar:**

- **Camada "Particle Emitter" (caminho C):** o ponto central é o Synfig renderizar qualquer tempo fora de ordem. Por isso a simulação não pode depender do quadro anterior. Cada partícula i tem nascimento, posição e velocidade sorteados com semente fixa a partir de i, e a posição no tempo t é calculada direto pela fórmula balística p = p0 + v·Δt + ½·g·Δt². Vento e arrasto entram com fórmulas fechadas, e a partícula usa como desenho um canvas filho. Assim qualquer quadro sai igual, até numa render farm.
- **Plugin (caminho B):** monta automaticamente a combinação Duplicate + Random + expressões, com parâmetros num arquivo de configuração.

### 16. Efeitos que faltam

**Já existem no Synfig e não precisam ser criados:**

- **Shake (tremor de câmera):** conversor Random na posição do grupo da câmera.
- **Loop:** camada Time Loop.
- **Blur, sombra, bevel e luma key:** camadas próprias.

**Faltam, e dá para montar:**

- **Glow:** num grupo, uma cópia borrada com blend Add.
- **Máscara (cutter):** blend methods Onto e Alpha Over.
- **Tom e realce (luz e sombra do personagem):** uma forma de sombra com blend Onto dentro do grupo do personagem, que só aparece onde há personagem. Um plugin pode montar esse conjunto num clique.

**Faltam de verdade:**

- **Deep compositing**, que não faz sentido sem um motor de profundidade.
- **Pré-visualização de efeitos em tempo real por GPU:** o caminho realista é usar a qualidade e a resolução reduzidas da área de trabalho e o render em segundo plano, e deixar a GPU para um projeto grande no core.

## 3D

O Synfig não tem nada de 3D. Mas a rotação 3D de peças planas dá para simular com a camada Perspective, e os modelos 3D dá para trazer do Blender como imagem ou como dados de câmera.

### 17. Rotação 3D de camadas

**No Harmony:** um desenho plano pode girar nos eixos X e Y, como um cartão no espaço: uma porta abrindo, uma placa virando.

**Como funciona por dentro:** os quatro cantos do cartão são girados em 3D e projetados na tela com perspectiva (x' = f·x / (f + z)). Depois a imagem é esticada entre os quatro cantos projetados.

**No Synfig hoje:** a camada Perspective (a antiga Warp) estica o que está embaixo entre quatro cantos. Basta animar os cantos à mão.

**Como criar:**

- **Sem programar:** ligar os quatro cantos da Perspective a conversores com seno e cosseno de um ângulo, aplicando a fórmula acima. Animar um único número (o ângulo) gira o cartão.
- **Plugin "Cartão 3D" (caminho B):** monta esses conversores num clique, com eixo (X ou Y), distância focal e ponto de pivô configuráveis.
- **Limite:** a Perspective não esconde o verso do cartão. Quando o ângulo passa de 90°, uma camada Switch troca para o desenho do verso.

### 18. Modelos 3D e troca de animação

**No Harmony:** importa modelos (FBX, OBJ, USDZ), anima dentro da cena 2D, e troca dados de animação em ATOM, USDA e USDZ com programas 3D.

**No Synfig hoje:** nada.

**Como criar:**

- **Modelos como imagem:** renderizar o objeto 3D no Blender com contorno (Freestyle ou Line Art) e cores chapadas, em sequência PNG com fundo transparente, e importar no Synfig. Visualmente é o que a maioria das séries 2D faz com carros e cenários 3D.
- **Câmera do Blender para o Synfig (caminho B):** um script no Blender exporta posição, rotação e zoom da câmera por quadro para um JSON. Um plugin de importação do Synfig lê o JSON e grava os waypoints no grupo de câmera (item 14). Assim o 2D anda junto com o 3D renderizado.
- **USD e ATOM:** só valem a pena se houver um pipeline 3D de verdade do outro lado. A biblioteca usd-core do Python lê USD, então o mesmo plugin pode aceitar USDA no lugar do JSON.

## Pipeline

No pipeline, o Synfig tem duas vantagens que o Harmony não tem: o arquivo é XML de texto, e há um renderizador de linha de comando. Com Git, Kitsu e Flamenco, todos open source, dá para montar um pipeline de estúdio sem escrever o servidor.

### 19. Servidor, banco de cenas e trabalho em equipe

**No Harmony:** o Harmony Server guarda as cenas num banco central. O animador pega a cena (check-out), ela fica travada para os outros, e ele devolve (check-in). O Control Center e o Web Control Center administram tudo isso, inclusive com envio de mudanças parciais.

**No Synfig hoje:** nada embutido.

**Como criar (montando, sem programar o servidor):**

- **Versão e travamento:** um repositório Git com Git LFS para imagens e áudio. Salve as cenas como .sif sem compressão: como é XML, o Git mostra o que mudou entre versões, coisa que o banco do Harmony não mostra. Para travar, use `git lfs lock` nas cenas.
- **Produção:** o [Kitsu](https://www.cg-wire.com/kitsu), da CGWire, é open source e controla tarefas, revisões e status por cena. Faz o papel do Toon Boom Producer.
- **Peças reaproveitáveis:** o Synfig pode importar outro .sif como canvas externo, por referência. Um personagem num arquivo único, referenciado por todas as cenas, é atualizado em todas quando o rig muda.

### 20. Render farm e render em lote

**No Harmony:** render em lote e em várias máquinas pelo servidor.

**No Synfig hoje:** o executável `synfig` renderiza pela linha de comando, com opções de tipo de saída (-t), arquivo (-o), threads (-T), tempo inicial e final (--begin-time e --end-time) e canvas específico (-c). Isso já é meio caminho de uma farm.

**Como criar:**

- **Simples:** um script Python que divide a cena em blocos de quadros e roda um `synfig` por bloco em cada máquina ou núcleo, salvando em PNG numa pasta compartilhada. Depois junta com FFmpeg.
- **Completo:** o [Flamenco](https://flamenco.blender.org), gerenciador de render farm do projeto Blender, é GPL e aceita tipos de job personalizados com um comando genérico (exec). Um job type "Synfig" divide a cena por quadros e chama o `synfig` em cada worker, com fila, prioridades e reenvio de falhas prontos.

### 21. Scripting

**No Harmony:** quatro interfaces de script. Scripting principal em Qt Script (parecido com JavaScript), módulos estendidos para desenhar e criar ferramentas, scripts de linha de comando no servidor e uma interface Python. Na versão Premium, ainda há um SDK em C++.

**No Synfig hoje:** plugins Python que recebem o arquivo, sem interface própria e sem acesso ao programa aberto: o Synfig salva, roda o script e recarrega a cena.

**Como criar:**

- **Biblioteca para quem escreve plugins (caminho B):** lxml com funções prontas (achar camada por nome, ler e escrever waypoints, criar conversores, exportar valores). Quase todos os plugins deste guia repetem essas operações, e a sangfroid ainda não está pronta para uso geral.
- **Diálogos para plugins (caminho B):** até o Synfig ganhar interface para plugins, o script pode abrir sua própria janela com tkinter (que vem com o Python) para pedir porcentagem, arquivo ou paleta.
- **Python dentro do Synfig (caminho C):** embutir o interpretador no synfig-studio e expor uma API de ações (as mesmas que o desfazer usa) e de seleção. É o projeto mais caro deste guia e o que mais destrava os outros: com ele, Breakdown, Xsheet e controles deixariam de exigir recarregar a cena.

### 22. Exportação para games

**No Harmony:** exporta esqueleto, desenhos e animação em dados crus para game engines, com um SDK para Unity. Também exporta sprite sheets e tem ossos próprios para games.

**No Synfig hoje:** exporta Lottie, que serve para web e apps, e sequências de imagem.

**Como criar:**

- **Sprite sheet (caminho B):** um plugin de exportação que renderiza a sequência pelo `synfig` e monta a folha com o Pillow, com um JSON de quadros no formato que Godot e Unity leem.
- **Godot Skeleton2D (caminho B):** o formato de cena do Godot (.tscn) é texto. Um exportador converte o Skeleton Layer em ossos Skeleton2D, cada peça em um Sprite2D preso ao osso e os waypoints em uma AnimationPlayer. Godot é MIT, então não há problema de licença.
- **Spine e DragonBones:** os runtimes do Spine exigem licença do Spine. Para um formato aberto equivalente, o JSON do DragonBones é o alvo melhor.

### 23. Templates e otimização de arquivos

**No Harmony:** biblioteca de templates de personagens e ações, arrastados para a cena. Na versão 25, também há comandos para remover paletas e desenhos não usados e juntar desenhos iguais.

**No Synfig hoje:** é possível importar .sif como canvas e exportar valores para a Library, mas não existe um navegador de templates.

**Como criar:**

- **Plugin "Inserir template" (caminho B):** lê uma pasta de .sif e copia o escolhido para a cena, renomeando valores exportados para não colidirem. Já há exemplo de código no fórum para copiar elementos de um template.
- **Plugin "Limpar cena" (caminho B):** remove valores exportados sem uso, camadas desativadas antigas e imagens importadas que nenhuma camada usa.
- **Painel de assets (caminho C):** miniaturas e arrastar para o canvas.

### 24. Ler arquivos do Harmony

**No Harmony:** uma cena é uma pasta com um arquivo .xstage e os desenhos em arquivos .tvg. O Harmony não exporta desenhos vetoriais individuais num formato aberto como SVG.

**O que dá para ler:**

| Parte | Formato | Dificuldade | O que se aproveita |
| --- | --- | --- | --- |
| Cena (.xstage) | XML | Baixa | Elementos, colunas, exposição dos desenhos, pegs, paleta, tamanho e FPS |
| Desenhos (.tvg) | Binário fechado, sem documentação | Alta | Paletas, preenchimentos, linhas centrais e parte da espessura, pelo decodificador [cpsdqs/tvg](https://github.com/cpsdqs/tvg) |
| Deformadores, Master Controllers, efeitos, nós | Dentro do .xstage | Não vale a pena | Nada. Refazer no Synfig com os itens 1 a 5 |

O decodificador tvg é em Rust, foi feito por engenharia reversa, lê o .xstage da versão 21 e parece arquivado. Quem adotar vai precisar manter o código. Um usuário também relatou um certificado no início dos arquivos vetoriais.

**Como criar (plugin de importação, caminho B):**

1. O plugin é registrado para arquivos .xstage e lê o XML com lxml.
2. Para cada coluna de desenhos, cria uma Switch Group. Para cada .tvg, chama o decodificador e converte o resultado em camadas Region (preenchimentos) e Advanced Outline (linhas com largura).
3. A exposição de cada coluna vira os waypoints de troca de desenho, em interpolação Constant.
4. Os pegs viram transformações de grupo, e a paleta vira cores exportadas na Library, já ligadas aos desenhos (item 11).
5. O que não foi traduzido vai para um relatório de texto ao lado da cena, para o rigger saber o que refazer.

**Se o estúdio ainda tem licença do Harmony:** um script dentro do Harmony, que tem módulos para editar desenhos, pode exportar os traços direto para JSON ou SVG, sem engenharia reversa. Falta confirmar até onde essa API expõe a geometria. Para rigs de cut-out, a exportação para games também serve: ela extrai esqueleto, desenhos e keyframes em XML, mas os desenhos chegam como imagem. Antes de distribuir um importador de .tvg, vale checar a licença do Harmony sobre engenharia reversa.

## Prioridades

Comece pelos plugins Python. Eles atacam o que mais pesa no dia a dia (paleta, lip sync, câmera, Xsheet e controles), cabem em dias ou semanas cada um e não dependem de o projeto Synfig aceitar mudanças.

**Quadro de prioridades (impacto × esforço):**

| Quadrante | Itens |
| --- | --- |
| Fazer primeiro (impacto alto, esforço baixo) | 11 Vincular paleta · 6 Lip sync de um clique · 14 Camera rig com multiplano · 19 Git, Git LFS e Kitsu · 20 Render farm com Flamenco · 7 Xsheet por CSV · 2 Estender o Controller Plugin |
| Projetos grandes (impacto alto, esforço alto) | 3 Conversor de IK em C++ · 21 Python dentro do Synfig · 7 Painel Xsheet · 9 Camada Raster Animation · 1 Camada Curve Deformer · 14 Câmera no core |
| Quando sobrar tempo (impacto baixo, esforço baixo) | 5 Plugin Breakdown · 17 Plugin Cartão 3D · 23 Templates e limpeza · 16 Glow e tom · 8 Grupo de referência para Shift & Trace · 22 Sprite sheet · 12 Scans em lote |
| Deixar para depois (impacto baixo, esforço alto) | 13 Painel de grafo de valores · 15 Camada de partículas · 10 Textured Outline · 8 Onion skin e Shift & Trace no core · 22 Exportador Godot · 18 USD e ATOM |

Ordem sugerida:

1. Escrever a biblioteca de apoio para plugins (item 21), porque quase todos os outros plugins a reutilizam.
2. Fazer os plugins do quadrante "Fazer primeiro", na ordem do quadro.
3. Escolher um único projeto grande para contribuir no core. O conversor de IK já tem um pull request para servir de base.
4. Deixar os itens de "Deixar para depois" para quando houver um time ou financiamento (o Synfig recebe apoio por Patreon e OpenCollective).

## Plano para o estúdio

Para o Synfig ficar à altura do Harmony no dia a dia do estúdio, o caminho é manter uma versão própria colada na oficial, avançar em fases e medir cada fase com cenas reais. Ele continua leve se as ferramentas novas forem plugins ou módulos opcionais, e se o desempenho for medido a cada mudança.

### Versão própria e licença

- **Branch do estúdio, não fork isolado:** compile o Synfig a partir do código-fonte, num repositório próprio que acompanha o oficial, e envie cada melhoria do core como pull request. O que for aceito deixa de ser código para manter sozinho.
- **Licença:** o Synfig é GPL-3.0. Usar e modificar dentro do estúdio não obriga a nada. Se o estúdio distribuir o programa modificado (por exemplo, para freelancers de fora), tem que entregar o código-fonte sob a mesma licença. Plugins Python que só lêem e escrevem arquivos .sif podem ter outra situação. Confirme com um advogado antes de decidir.

### Leveza e desempenho

O Synfig já é leve no requisito mínimo: CPU dual-core de 2 GHz e 2 GB de RAM. O problema é a velocidade em cenas grandes: o render não usa GPU, e o paralelismo depende da renderização em segundo plano.

1. **Use o que já existe:** modo Draft (desliga filtros pesados na área de trabalho), modo de baixa resolução, cache e render em segundo plano para scrub suave.
2. **Benchmark do estúdio:** um conjunto de cenas reais com três medidas (tempo para abrir, quadros por segundo no scrub e segundos por quadro no render), rodado na integração contínua a cada mudança. Sem isso, cada recurso novo deixa o programa um pouco mais pesado sem ninguém perceber.
3. **Perfilar antes de otimizar:** um animador da comunidade achou gargalos concretos, como chamadas repetidas a getenv ao abrir projetos (corrigido na 1.4.3 para Windows) e excesso de pedidos de redesenho da área de trabalho. É esse tipo de ponto que o profiler encontra.
4. **Proxies para imagens grandes:** usar versões reduzidas das imagens na área de trabalho e as originais só no render final.
5. **GPU por último:** é o maior ganho e o maior custo, por isso fica na fase 3.

Regra para manter leve: um recurso só entra no core se não puder ser plugin.

### Equipe mínima

| Papel | Faz |
| --- | --- |
| Dev C++ (core e GTK) | Conversor de IK, painéis, desempenho, camadas novas |
| Dev Python (plugins e pipeline) | Biblioteca de plugins, plugins da fase 1, farm, Git e Kitsu |
| Rigger ou TD | Define o que cada ferramenta precisa fazer, monta os rigs de teste, aprova cada portão |
| Animadores do estúdio | Usam as versões de teste em cenas reais e cronometram as tarefas |

### Como medir se chegou ao nível do Harmony

Escolha as tarefas que o estúdio mais repete (montar o rig de um personagem, fazer o lip sync de 30 segundos de diálogo, animar um plano, renderizar e entregar) e cronometre cada uma no Harmony e no Synfig. Uma fase só termina quando o portão dela é cumprido.

**Roadmap (fases em sequência, sem datas):**

| Fase | Conteúdo | Portão ao final |
| --- | --- | --- |
| 0 · Base | Compilar e CI próprios, benchmark de cenas, Git LFS e Kitsu, render farm Flamenco, biblioteca de plugins | Cenas reais na farm e no Git |
| 1 · Plugins | Paleta vinculada, lip sync em 1 clique, camera rig, Xsheet por CSV, controles e breakdown, importar .xstage | Curta-piloto feito inteiro no Synfig |
| 2 · Core | Conversor de IK, painel Xsheet, Python embutido, onion skin avançado, workarea multithread | Tarefas no tempo do Harmony |
| 3 · Avançado | Camada raster, câmera no core, Curve Deformer, partículas, render por GPU | Série em produção |

O portão em destaque é o decisivo: um curta-piloto feito inteiro no Synfig mostra onde o estúdio ainda depende do Harmony, antes de investir no core.

## Fontes

- [Toon Boom: diferenças entre as edições do Harmony](https://helpcentre.toonboom.com/hc/en-ca/articles/48469423225491-What-is-the-difference-between-the-Harmony-Editions)
- [Toon Boom: Harmony Premium, planos e recursos](https://shop.toonboom.com/en/subscriptions/harmony-premium)
- [Toon Boom: notas da versão Harmony 25](https://docs.toonboom.com/help/harmony-25/premium/release-notes/harmony/harmony-25-release-notes.html)
- [Toon Boom: scripting no Harmony](https://docs.toonboom.com/help/harmony-24/premium/scripting/about-scripting.html)
- [Toon Boom: exportação para games](https://docs.toonboom.com/help/gaming-22/gaming/about-gaming-home.htm)
- [Synfig: notas da versão 1.5.0](https://synfig.readthedocs.io/en/latest/releases/development/1.5.0.html)
- [Synfig: notas da versão 1.4.0](https://synfig.readthedocs.io/en/latest/releases/stable/1.4.0.html)
- [Synfig: plugins](https://synfig.readthedocs.io/en/latest/plugins.html)
- [Synfig: estrutura do código](https://synfig-docs-dev.readthedocs.io/en/latest/common/structure.html)
- [Synfig: introdução (animação quadro a quadro)](https://synfig.readthedocs.io/en/stable/quick_start/introduction.html)
- [Synfig: Brush Tool](https://synfig.readthedocs.io/en/latest/_sources/tools/brush.rst.txt)
- [Synfig: linha de comando](https://wiki.synfig.org/Synfig_CLI_syntax)
- [Wikipedia: Synfig (versões)](https://en.wikipedia.org/wiki/Synfig)
- [Controller Plugin, de Veer Metri](https://github.com/veermetri05/controller-plugin)
- [Fórum Synfig: IK para ossos](https://forums.synfig.org/t/inverse-kinematic-for-bones/3068)
- [Fórum Synfig: ValueAtTime com Time Loop](https://forums.synfig.org/t/valueattime-in-synfig/17132)
- [Fórum Synfig: plugin Free-form deform](https://forums.synfig.org/t/free-form-deform-plugin/2740)
- [Fórum Synfig: importar TSV do Rhubarb](https://forums.synfig.org/t/help-me-please-im-new-to-the-group-importing-tsv-files/12656)
- [Fórum Synfig: câmera móvel](https://forums.synfig.org/t/moveable-camera-do-i-even-need-it/2040)
- [Fórum Synfig: análise de otimização (Curve Warp)](https://forums.synfig.org/t/sunglasses-short-synfig-animation-detailled-analysis-for-optimization/13482)
- [sangfroid, biblioteca Python para .sif](https://sangfroid.readthedocs.io)
- [Flamenco: lista de comandos](https://flamenco.blender.org/usage/jobs-tasks-commands/commands)
- [Kitsu e Flamenco sem NAS (CGWire)](https://blog.cg-wire.com/flamenco-without-nas-kitsu/)

* [cpsdqs/tvg, decodificador de .tvg do Harmony](https://github.com/cpsdqs/tvg)
* [FileInfo: formato .xstage](https://fileinfo.com/extension/xstage)
* [OpenToonz: pedido de importação de .tvg](https://github.com/opentoonz/opentoonz_docs/issues/146)
* [Synfig: site oficial (licença GPL v3 e requisitos)](https://www.synfig.org/)
* [Synfig 1.3.5: modo Draft](https://www.synfig.org/2017/12/25/synfig-studio-1-3-5-released)
* [Synfig 1.4.3: otimizações de getenv](https://synfig.readthedocs.io/en/latest/releases/stable/1.4.3.html)
* [Fórum Synfig: CPU cheia e GPU em 0%](https://forums.synfig.org/t/cpu-full-and-gpu-0/11830)
