# O que o Lullaby tem em parte

Checklist da fase 8 do [plano](PLAN.md): as 779 funções do Harmony que o Lullaby tem só em parte, em 30 tarefas e na ordem de execução. O texto de cada linha diz como a função estava em 2026-12-08.

Marque uma linha só depois de testar a função no programa. Muitas notas vieram da leitura do código e da documentação: comece cada tarefa conferindo as linhas dela.

## 1. T7.1 · Borracha e cortador vetoriais (3)

- [x] **Eraser tool:** Eraser Tool (Shift+E) apaga linhas e áreas vetoriais, com tamanho e pressão; o Brush Tool continua apagando em bitmap
- [x] **Trim Extra Lines / Align Handles After Trim:** opções da Draw Tool; o Cutter Tool também apara linhas já desenhadas
- [x] **Remove Art Inside Selection:** Cutter Tool (Shift+C), Apagar dentro ou fora, com a opção Todos os desenhos

## 2. T7.2 · Painel de troca de desenhos (8)

- [x] **Animate lip-sync in Timeline, Library or Drawing Substitutions:** painel Troca de desenhos, Xsheet e plugin de lip-sync
- [x] **Animate Lip-Sync manually (Timeline, Library, Drawing Substitutions):** painel Troca de desenhos: avance o quadro e clique na boca
- [x] **Drawing Substitutions view:** painel Troca de desenhos, com miniaturas
- [x] **Layer Selection mode:** lista de peças no topo do painel, quando a seleção tem mais de uma
- [x] **Seleção do desenho exposto no quadro atual:** clique na miniatura, controle deslizante ou nome
- [x] **Parameters column drag to swap:** arraste o valor de Active Layer Name no painel Params
- [x] **Previous / Next Drawing (substituição):** Ctrl+[ e Ctrl+]
- [x] **Drawing Substitution: Create Key Exposure:** opção no painel

## 3. T7.3 · Pivô por desenho (4)

- [x] **Pivot tool:** ferramenta Pivô (Shift+P): clique ou arraste no palco
- [x] **Drawing Pivot properties (Set Pivot for Symbol on All Frames, Reset Pivot, Copy Pivot to Parent):** opções Todos os desenhos, Zerar pivô, Copiar para o Peg pai, copiar e colar
- [x] **Set multiple permanent pivots:** ferramenta Pivô em Camadas selecionadas
- [x] **Permanent pivot reposition (Advanced Animation tools):** opção Manter poses, que recalcula a posição em cada chave

## 4. T8.1 · Xsheet e exposições (56)

- [x] **Optimize Drawings (Unused Drawings tab):** Botão Desenhos sem uso na Linha do tempo: lista, escolha e um só desfazer
- [x] **Create Drawing:** Alt+Shift+R, ou menu Desenhos na Xsheet
- [x] **Create Empty Drawing:** Alt+Shift+R na célula, vale até a próxima exposição
- [x] **New empty drawing (Alt+Shift+R):** Alt+Shift+R, na Xsheet ou com a peça selecionada
- [x] **Add Column dialog:** Painel Xsheet (T2.3) tem uma coluna por Switch Group; faltam os outros tipos de coluna e o diálogo de criação
- [x] **Reuse Existing Element (coluna clone):** Colar como clone na Node View (T6.1) compartilha a camada e as exposições; sem diálogo na Xsheet
- [x] **Column Properties dialog:** duplo clique no nome da coluna
- [x] **Select Colour dialog (cor de camada e de coluna):** Cor da camada no nó, na Xsheet e na Linha do tempo
- [x] **Sequence Fill dialog:** Ctrl+M na Xsheet
- [x] **Fill Selection dialog:** Ctrl+T
- [x] **Fill Empty Cells:** menu Preencher
- [x] **Hold Exposure (3, 4, 5 células):** lista Segurar, de 1 a 6 quadros
- [x] **Increase / Decrease Exposure:** + e − na Xsheet; as próximas células andam
- [x] **Clear Exposure / Clear Exposure and Pull:** menu Exposição; puxar é Ctrl+Delete
- [x] **Fill Selection, Sequence Fill, Fill Cells Randomly:** menu Preencher, Ctrl+T e Ctrl+M
- [x] **Cut / Copy cells from Xsheet:** Ctrl+X, Ctrl+C e Ctrl+V
- [x] **Change Track Colour / Default Track Colour:** Menu da camada na Linha do tempo
- [x] **Collapse / Expand / Collapse All / Expand All:** Menu e botões da Linha do tempo
- [x] **Gestural Drag Mode:** arraste pela faixa à esquerda da seleção; liga e desliga em Opções
- [x] **Delete Columns:** botão direito no nome da coluna, com Ctrl+Z
- [x] **Fill range with same drawing, sequence, cycle or random:** menu Preencher
- [x] **Increase and Decrease Exposure:** + e −, empurrando e puxando
- [x] **Delete Selected Drawings:** menu Desenhos na Xsheet, com Ctrl+Z
- [x] **Move cells by dragging (copy, insert):** arraste; Ctrl copia e Shift insere
- [x] **Rippling and overwriting exposure in Timeline:** Arrastar o fim do desenho: lado esquerdo (amarelo) empurra, lado direito (azul) sobrescreve
- [x] **Clone layers and columns (drawings only):** Duplicar camada; desenhos ligados entre cópias não confirmado
- [x] **Duplicate Drawings:** Alt+Shift+D
- [x] **Extend Exposure of Previous Drawing preference:** menu Opções da célula
- [x] **Insert Blank Cell:** Shift+J
- [x] **Print Xsheet:** imprime ou salva em PDF as colunas visíveis
- [x] **Show/Hide Thumbnails (e opacidade da camada na Timeline):** Miniaturas por camada ou em todas, e opacidade editável na Linha do tempo
- [x] **Drawing Exposure (blocos de exposição por desenho):** Blocos com o nome do desenho na Linha do tempo
- [x] **Column Header (menu de botão direito, caminho da pasta de desenhos):** menu no nome da coluna; o caminho fica em Propriedades
- [x] **Increase/Decrease Exposure e Overwrite/Insert Modes:** botão Inserir ou tecla Insert
- [x] **Key Exposures: Add Key Exposure:** menu Exposição
- [x] **Remove Key Exposure:** menu Exposição
- [x] **Extend Exposure:** F5
- [x] **Swap multiple drawings at once:** Ctrl+[ e Ctrl+] na seleção: uma célula troca até o fim da exposição, um bloco troca só o bloco
- [x] **Rename Drawing / Rename Drawing with Prefix:** Ctrl+D e menu Desenhos
- [x] **Keyframe with drawing duplication:** menu Desenhos, Duplicar desenhos e adicionar keyframe
- [x] **Extend Exposure for Scene Duration:** opção ao adicionar coluna
- [x] **Add Synced Drawing Layer / Convert to Synced Drawing Layer:** menu da coluna
- [x] **Add Columns from the Xsheet:** Menu "New Drawing" da Xsheet cria um Drawing (T5.2); sem diálogo de tipos de coluna
- [x] **Sync layers (Add Synced Drawing Layer):** menu da coluna, com ícone de corrente nas ligadas
- [x] **Sync two or multiple layers:** selecione as colunas e use Sincronizar camadas com
- [x] **Unsync layer:** menu da coluna
- [x] **Navigate drawings, layers and frames (F, G, H, J, comma, period):** Alt+vírgula e Alt+ponto (desenho), vírgula e ponto (quadro), Alt+setas (nó), setas na Linha do tempo (camada e quadro)
- [x] **Advanced column types (Timing, 3D Path, 3D Rotation, Bezier, Ease, Expression, Annotation):** Valores exportados e conversores do Synfig fazem papel parecido; sem colunas na Xsheet
- [x] **Xsheet column display options (empty cells, row units, held exposure style):** menu Colunas, Exibir
- [x] **Column Editor (Advanced Element Mode):** Duplo clique no nome da coluna: nome, tipo, caminho, desenhos e ativar a camada
- [x] **Advanced Add Column dialog (Create New / Reuse Existing Folder / Use Existing Element):** Clone do Node View reusa desenhos (T6.1); sem diálogo e sem pastas de elemento
- [x] **Xsheet column filtering (drawing, sound, annotation, 3D path, function):** Painel Xsheet (T2.3) lista Switch Groups; sem filtros por tipo
- [x] **Xsheet default add column and width:** Painel Xsheet (T2.3); sem opção. Não confirmado
- [x] **Extend Exposure of Previous Drawing:** menu Opções da célula
- [x] **Xsheet zoom levels:** Ctrl+roda, de 50% a 200%
- [x] **Gestural Drag default:** a opção fica salva entre sessões

## 5. T8.2 · Timeline, keyframes e curvas (62)

- [x] **Set Ease Type (Slow, Medium, Fast ease-in, ease-out e ease-in/out):** menu Animação: presets nos dois lados, ou só em Suavização de entrada / de saída
- [x] **Retime / Retime Transformation node:** nós Mudar ritmo (imagem, com Pegs e tudo que entra) e Mudar ritmo da transformação (só o movimento) na Node View, com a curva em keyframes; Animação > Mudar ritmo... põe o nó sozinho num desenho ou Peg do grafo, e fora do grafo usa um grupo
- [x] **Remove Frames dialog:** Dá para apagar e mover keyframes e waypoints; sem comando que remove quadros em todas as camadas
- [x] **Timeline Scene Marker dialog:** Keyframes do Synfig têm nome e descrição; sem duração nem cor
- [x] **Send to Function View:** menu do parâmetro > Mostrar nos gráficos
- [x] **Insert or remove frames at any point:** Keyframes com deslocamento de tempo; sem inserir quadros em branco em todas as camadas
- [x] **Scene Markers (name, colour, length, note):** Keyframes com nome e descrição; sem cor nem duração
- [x] **Mark Current Frame:** Adicionar keyframe no quadro atual
- [x] **Delete Scene Markers:** Remover keyframe
- [x] **Add Frames (start, end, before, after selection):** Keyframes com deslocamento de tempo; sem diálogo que insere quadros em todas as camadas
- [x] **Remove Selected Frames:** a faixa de reprodução é a seleção; Canvas > Remove Frames in Playback Range tira os quadros de todas as camadas
- [x] **Edit Scene Marker:** Keyframe tem tempo e descrição; sem cor nem duração
- [x] **Move Scene Markers by dragging:** Arrastar keyframes na régua de tempo
- [x] **Scene Marker view and Marker List:** Painel Keyframes lista os keyframes; sem busca nem cor
- [x] **Set Ease Type presets (slow, medium, fast ease-in/out):** Animation > Fast, Medium e Slow Ease (entrada e saída juntas)
- [x] **Set Ease for Multiple Parameters:** os presets de ease valem para todos os parâmetros das camadas selecionadas, na faixa de reprodução
- [x] **Ease handles on function curves:** painel Graphs: alças de entrada e saída nos pontos selecionados, de vários parâmetros juntos
- [x] **Animate Mode (Off, Current Frame, Onion Skin Range):** botão de animação (desligado ou quadro atual) e Animação > Animar a faixa do onion skin: a edição também move os keyframes que o onion skin cobre
- [x] **Reset / Reset All / Reset All Except Z:** Só existe Redefinir Pose para ossos; para camadas é preciso desligar o parâmetro à mão
- [x] **Clear All Values:** Desconectar parâmetro tira a animação, um parâmetro por vez
- [x] **Separate Position (X, Y, Z independentes):** Animation > Tipos de valor > Posição: X e Y separados, mantendo as chaves; Z já é separado (Z Depth)
- [x] **Add Keyframe on all parameters (F6):** Keyframes do Synfig são da cena e travam waypoints vizinhos; não gravam todos os parâmetros do rig
- [x] **Go to Previous / Next Keyframe (flip through poses):** Ir ao keyframe anterior e seguinte da cena; não só os da camada selecionada
- [x] **Flip Horizontal-Animation / Flip Vertical-Animation:** Escala negativa animável no Synfig; sem botão que já cria o keyframe de espelho
- [x] **Create Function Step On dialog:** Animation > Steps On..., com o número de quadros por passo
- [x] **Set Ease on Keyframes dialog:** menu Animação > Definir suavização..., em todos os keyframes da seleção ou do intervalo de reprodução
- [x] **Auto-Apply preference:** Painel Coordenadas: "Aplicar na hora" ligado muda a cena a cada edição; desligado, espera o botão Aplicar. O painel Params aplica sempre na hora
- [x] **Centre on Selection (O):** Linha do tempo: tecla O ou menu Centralizar na seleção; abre os grupos em volta da camada
- [x] **Animate Off mode (offset the whole animation):** com o Animation Mode desligado, editar um valor animado pergunta se desloca a animação inteira
- [x] **Select Next / Previous Keyframe, Select Left / Right Handle:** painel Graphs: Alt+seta escolhe o keyframe, Alt+Shift+seta escolhe a alça, e as setas mudam a alça quadro a quadro
- [x] **Auto Load Selection / Load / Add / Remove Selection:** Painel Graphs, botão View: carregar a seleção sozinho, ou carregar, adicionar e remover os parâmetros selecionados
- [x] **Show Motion / Rotation / Scale / Skew, Show Current Frame, Toggle Grid:** botões de filtro, grade e quadro atual no painel Graphs
- [x] **Hold Value Editor (stepped velocity):** Animation > Steps On..., com quadro inicial, final e passo
- [x] **Set Ease for Multiple Parameters:** os presets de ease valem para todos os parâmetros das camadas selecionadas, na faixa de reprodução
- [x] **Keyframes versus control points:** botão direito no caminho de movimento > Adicionar ponto de controle: molda a trajetória sem ter quadro; os keyframes ficam onde estão
- [x] **Coordinates and Control Points view:** Painel Coordenadas: valor, tempo, interpolação, tensão, continuidade, viés e ease do keyframe no quadro atual; anterior, próximo, adicionar e remover
- [x] **Default Continuity, Bias and Tension preferences:** Preferências > Edição: TCB padrão dos waypoints novos
- [x] **Expression columns:** menu do parâmetro > Função > Nova expressão... calcula o valor com uma fórmula em texto; a animação que existia continua disponível como `base`
- [x] **Expression API (value, currentFrame, numFrames, math functions):** `value("nome", quadro)` lê outra curva em qualquer quadro; `currentFrame`, `numFrames`, `fps` e 25 funções matemáticas. Fórmula única, sem variáveis nem laços de JavaScript
- [x] **Create 3D Path / Create Bezier / Create Ease function:** menu do parâmetro > Função: nova trajetória, Bezier ou suavidade, já com nome para outros parâmetros usarem
- [x] **Shared function lists (3D Path, Bezier, Ease, Velobased, Expression, Connected):** filtro no painel Library (trajetórias, Bezier, suavidade, convertidos, em uso); menu do parâmetro > Função > Usar... liga a uma função do mesmo tipo. Velobased fica com a curva de Mudar ritmo
- [x] **Ease function:** Função > Nova suavidade: as chaves novas já nascem com ease; duração da entrada e da saída em quadros no painel Graphs, por alça ou número
- [x] **Bezier function:** Função > Nova Bezier: curva moldada pelas alças do painel Graphs (reta, canto, suave)
- [x] **Interpolation display (black = motion, red = stop-motion):** a timeline desenha o waypoint Constant em vermelho e os de movimento em outras cores
- [x] **Constant Z:** preferência em Edição: keyframes novos da Profundidade Z são constantes
- [x] **Adjust Bezier curve velocity (Straight, Corner, Smooth handles):** painel Graphs: botões Reta, Canto e Suave
- [x] **Adjust Ease curve velocity (ease-in and ease-out frames):** painel Graphs: campos Entrada e Saída, em quadros, ou arraste da alça
- [x] **Animate mode: Animate Off:** com o Animation Mode desligado, editar um valor animado pergunta se desloca a animação inteira
- [x] **Function editor and Function view:** painel Graphs: curvas, alças, ease em quadros, velocidade e filtros
- [x] **Create Steps On (stepped values for multiple parameters):** Animation > Steps On (2, 3, 4 ou N quadros) em todos os parâmetros das camadas selecionadas
- [x] **Show Control button and Show Control command:** Animação > Mostrar trajetória (Shift+F11): caminho da camada no palco, com um ponto por quadro e os keyframes para arrastar; as alças dos parâmetros já apareciam
- [x] **Display velocity curve (Position:Velocity):** painel Graphs, botão Velocity: curva de velocidade pontilhada
- [x] **Enable Constant Z in Function view:** opção Z constante no botão Ver do painel Graphs
- [x] **Set layer parameter types (Position 3D Path or Separate, Scale Locked or Separate):** Animation > Tipos de valor: posição com X e Y juntos ou separados; escala travada (Y acompanha X na mesma proporção), junta ou separada; as chaves ficam
- [x] **Function view (curvas de função, alças de Bezier, keyframes, velocidade, tipos de função):** painel Graphs, com o botão Vista para filtros por tipo, velocidade e grade
- [x] **Linear Motion (ponto da trajetória):** botão direito no keyframe da trajetória: Movimento linear, Canto ou Suave
- [x] **Stop-Motion Keyframe:** Animation > Stop Motion Keyframes, na faixa de reprodução
- [x] **Motion Keyframe:** Animation > Motion Keyframes, na faixa de reprodução
- [x] **Set Keyframe at Frame One on First Transform:** preferência em Edição: a primeira mudança guarda o valor antigo em um keyframe no primeiro quadro
- [x] **Function Editor: show grid and constant Z:** grade e Z constante no botão Ver do painel Graphs
- [x] **Timeline filters (groups, effects, sound, waveforms, unconnected nodes):** Linha do tempo: botão Mostrar, com grupos, efeitos, som, ondas do som e nós desconectados
- [x] **Show End of Scene Marker:** linha vermelha na régua de tempo

## 6. T8.3 · Transformar, selecionar e fazer breakdown (41)

- [x] **Select: rotate, scale (Shift keeps proportion), skew:** Seleção múltipla de pontos/alças com rotação, escala proporcional com Shift e cisalhamento interativo (`DuckDrag_Combo` / modo Inclinar) (T8.3)
- [x] **Select: lasso and marquee modes:** Seletor `Retângulo` / `Laço` em `Renderer_Dragbox` + `Duckmatic::select_ducks_in_polygon` (T8.3)
- [x] **Select artwork in several layers (selected, all visible, synced):** Seletor de escopo (`Camadas selecionadas`, `Todas as camadas visíveis`, `Camadas sincronizadas`) em `CanvasView::rebuild_ducks` e Opções da ferramenta Transformar (T8.3)
- [x] **Reposition All Drawings tool:** Popover `Reposicionar todos os desenhos...` nas Opções da ferramenta Transformar e `LayerKeys::reposition_all_drawings` deslocando, girando ou escalando a arte de todos os desenhos de uma camada Switch sem mexer no Peg (T8.3)
- [x] **Reposition All Drawings on synced layers:** Opção `Incluir camadas sincronizadas` em `Reposicionar todos os desenhos...` aplicando o mesmo deslocamento a todas as camadas Switch irmãs em um único Ctrl+Z (T8.3)
- [x] **Breakdown Assistant view and toolbar:** Painel fixo `Assistente de Breakdown` (`Dock_Breakdown`, `synfigapp::Breakdown`) ao vivo com slider, overshoot, botões de posição, nudge e modos de seleção (T8.3)
- [x] **Percentage buttons (-125 to 125):** Botões de posição `-125%`, `-75%`, `-25%`, `0%`, `25%`, `50%`, `75%`, `100%`, `+125%` no painel Assistente de Breakdown (T8.3)
- [x] **Selection modes (Timeline, Node, Auto):** Seletor `Automático` / `Linha do tempo` / `Visualização de Nós` integrado à seleção da Node View e da Timeline (T8.3)
- [x] **Transform tool:** Transformação múltipla de camadas e alças com **Pivô temporário** compartilhado (`Temp Pivot` / `Reset Pivot`), marcador no palco e limpeza automática ao trocar de seleção (T6.3, T8.3)
- [x] **Skew tool:** Modo `Inclinar` na ferramenta Transformar com arrasto de cisalhamento interativo (`DuckDrag_Combo`) e `LayerKeys::skew` em um único Ctrl+Z (T8.3)
- [x] **Peg Selection Mode:** Botão `Modo de seleção de Peg` nas Opções da ferramenta Transformar redirecionando cliques na arte para o Peg controlador (`LayerKeys::resolve_peg_target`) (T6.3, T8.3)
- [x] **Flip Horizontal / Flip Vertical:** Botões `Espelhar H` / `Espelhar V` nas Opções da ferramenta Transformar e comandos no menu Animação (`LayerKeys::flip`, respeitando camadas travadas) (T6.1, T8.3)
- [x] **Nudge on Z-axis (Alt + setas):** Empurrão no eixo Z (`Alt+Cima/Baixo` nos modos Transladar/Manter tamanho ou com opção ativa, além de `Ctrl+Alt+Cima/Baixo` e botões `-Z`/`+Z`) via `LayerKeys::nudge_z` (T8.3)
- [x] **Select Parent / Select Child / Select Children:** Atalhos de pai, filho, irmãos e comando `Selecionar todos os filhos` (`RELATION_ALL_CHILDREN`) no menu Editar (T6.3, T8.3)
- [x] **Position Buttons (-125, -75, -25, 0, 25, 75, 125) e Nudge:** Botões de posição `-125%..+125%` e empurrão `−`/`+` com passo configurável (`±1%`, `±5%`, `±10%`) no painel Assistente de Breakdown (T8.3)
- [x] **Slider (Allow Overshoots, Snap Slider Handle, Auto-Apply, tamanho) e Selection Mode (Auto, Timeline, Node):** Controle deslizante ao vivo com `Overshoot`, `Alinhar` (5%), `Aplicar automaticamente`, tamanho normal/grande e modos `Automático`/`Linha do tempo`/`Visualização de Nós` (T8.3)
- [x] **Select Parent / Child / All Children / Previous / Next Element (com opção de pular efeitos):** Comandos de pai, filho, todos os filhos e irmãos (pulando efeitos ou incluindo efeitos) no menu Editar (T6.3, T8.3)
- [x] **Lock All / Unlock All / Lock All Others:** Comandos em massa de travar/destravar todas ou todas as outras camadas no menu Camada e no menu da Linha do tempo, em um único Ctrl+Z (T8.3)
- [x] **Peg selection mode of Transform tool:** Botão `Modo de seleção de Peg` integrado ao clique de camada da ferramenta Transformar (`state_normal.cpp`) (T8.3)
- [x] **Nudge layer on Z axis (Alt+Up/Down):** Empurrão em `z_depth` por `Alt+Cima/Baixo` (e `Ctrl+Alt+Cima/Baixo` / menu Animação / botões `-Z`/`+Z`) em um único passo de desfazer (T8.3)
- [x] **Lasso / Marquee / Easy Drag / Snap and Align:** Modos `Retângulo`/`Laço`, `Arrasto fácil` (arrastar camada selecionada direto pela arte) e `Alinhar e ajustar` nas Opções da ferramenta Transformar (T8.3)
- [x] **Break down extra views into existing layers:** Comando `Distribuir vistas extras nas camadas existentes` no menu Camada e nas Opções da ferramenta Transformar (`LayerKeys::breakdown_extra_views`) distribuindo vistas extras em camadas Switch/Grupo existentes em um único Ctrl+Z (T8.3)
- [x] **Breakdown Assistant view (Allow Overshoot, Auto-Apply, Position Buttons, Nudge):** Painel fixo `Assistente de Breakdown` (`Dock_Breakdown`) com overshoot, auto-apply, botões de posição e nudge em um único passo de desfazer (T8.3)
- [x] **Translate tool (Advanced Animation):** Modo `Transladar (XYZ)` nas Opções da ferramenta Transformar com deslocamento X/Y e empurrão Z por `Alt+Cima/Baixo` ou `-Z`/`+Z` (T8.3)
- [x] **Advanced Animation tools (Translate, Rotate, Scale, Skew, Maintain Size):** Seletor de modos (`Transformar`, `Transladar (XYZ)`, `Rotacionar`, `Escalar`, `Inclinar`, `Manter tamanho`) nas Opções da ferramenta Transformar com compensação de escala reversível em Z (T8.3)
- [x] **Lock layers (Lock, Unlock, Lock All, Unlock All, Lock All Others):** Cadeado clicável na Linha do tempo, comandos em massa e bloqueio de edição de parâmetros/exposições em camadas travadas (T8.3)
- [x] **Mixed Manipulation Mode:** Opção `Manipulação mista` incluindo deformadores (`lullaby_curve_deform` / `skeleton`) junto com Pegs e desenhos na mesma seleção e arrasto (T6.3, T8.3)
- [x] **Control Selection Mode (lasso on deformation controls):** Opção `Seleção de controles (Laço)` ativando seleção por laço filtrada exclusivamente para pontos de controle de deformadores (T8.3)
- [x] **BBox Selection Style:** Seletor de estilo da caixa delimitadora (`Caixa sólida`, `Caixa tracejada`, `Cantos`, `Oculta`) em `Renderer_BBox` e Opções da ferramenta Transformar (T8.3)
- [x] **Set Layer Opacity in Timeline (T):** Campo de opacidade na Linha do tempo e atalho `T` que abre o ajuste de opacidade da camada selecionada (T8.3)
- [x] **Peg Selection Mode button (Tool Properties):** Botão `Modo de seleção de Peg` no topo das Propriedades da ferramenta Transformar (T8.3)
- [x] **Lock layer:** Cadeado clicável na Linha do tempo e menu Camada bloqueando seleção no palco e edição de parâmetros/exposições (T8.3)
- [x] **Enable / Disable All layers:** Comandos `Ativar todas as camadas` e `Desativar todas as camadas` no menu Camada e na Linha do tempo, com um único Ctrl+Z (T8.3)
- [x] **Nudge:** Setas do teclado empurram alças ou camadas selecionadas (Shift = 10×) respeitando o fator de empurrão e camadas travadas (`LayerKeys::nudge_xy`) (T8.3)
- [x] **Flip Horizontal / Vertical:** Botões `Espelhar H` / `Espelhar V` nas Opções da ferramenta Transformar e menu Animação (`LayerKeys::flip`) (T6.1, T8.3)
- [x] **Paste Drawing Object in Place:** Comando `Colar objeto de desenho no lugar` (`Ctrl+Shift+V`) em `LayerActionManager` preservando sempre as coordenadas originais (T8.3)
- [x] **Select All / Select None / Invert Selection:** Selecionar tudo, desmarcar tudo e `Inverter seleção` (`Ctrl+Shift+I`) no menu Editar (T8.3)
- [x] **Bounding Box Selection Style:** Estilo configurável da caixa de seleção (`Caixa sólida`, `Caixa tracejada`, `Cantos`, `Oculta`) persistido em `transform.bbox_style` (T8.3)
- [x] **Nudging Factor:** Preferência `Fator de empurrão` (`transform.nudge_factor`) nas Opções da ferramenta Transformar e em Preferências › Edição (T8.3)
- [x] **Rotation Lever with Transformation Tools:** Opção `Alavanca de rotação` (`transform.rotation_lever`) nas Opções da ferramenta Transformar e Preferências › Edição, estendendo e destacando a alavanca de rotação no palco (T8.3)
- [x] **Paste Behaviour (normal, to centre if outside, always to centre):** Preferência `Comportamento ao colar` (`Normal`, `Centralizar se fora da vista`, `Sempre centralizar na vista`) em Preferências › Edição aplicada em `LayerActionManager::paste` via `LayerKeys::apply_paste_behaviour` (T8.3)

## 7. T7.6 · Colar especial e ciclos (8)

- [x] **Paste Special without drawing files:** Colar especial (`Ctrl+B` na Xsheet e Linha do tempo, `synfigapp::PasteSpecial`) com opção `Copiar arquivos de desenho` desmarcada por padrão, colando exposições e timing sem duplicar camadas de desenho (T7.6)
- [x] **Loop / Loop Transformation node:** Nós `Loop` (imagem) e `Loop-Transformação` (`loop_transform`) no catálogo da Node View (`Timing`) com modos `Repetir`, `Vai e volta (Ping-Pong)` e `Repetir e somar deslocamento` avaliados em `Layer_LullabyNodeGraph` (T7.6)
- [x] **Create Cycle:** Comando `Criar ciclo...` na Xsheet (`XsheetModel::create_cycle`) e na Linha do tempo (`PasteSpecial::create_cycle`) repetindo exposições e keyframes com suporte aditivo em um único Ctrl+Z (T7.6)
- [x] **Create Cycles (Paste Cycle):** Comando `Colar ciclo...` com modos `Normal`, `Reverso`, `Ida > Volta` e `Volta > Ida` + acumulação aditiva de pose em um único Ctrl+Z (T7.6)
- [x] **Copy cells / Paste cells with presets (All Drawings Attribute, Keyframes Only, Exposures Only):** Popover `Colar especial` na Xsheet e Linha do tempo com predefinições `Todos os atributos de desenho`, `Apenas keyframes`, `Apenas exposições` e `Personalizado` (posição, rotação, escala, inclinação, deformação, reverso e aditivo) (T7.6)
- [x] **Paste Special (move only selected keyframes):** Popover `Colar especial` (`Ctrl+B`) na Linha do tempo com filtro `Apenas keyframes` e seleção por canal (posição, rotação, escala, inclinação, deformação) (T7.6)
- [x] **Paste Cycle (number of cycles; Normal, Reverse, Forward > Reverse, Reverse > Forward):** Popover `Colar ciclo` / `Criar ciclo` na Xsheet e na Linha do tempo com número de ciclos (`1..200`), 4 modos de direção e opção aditiva (T7.6)
- [x] **Paste Special in Node View (Create New Columns):** Comando `Colar especial...` (`Ctrl+Shift+V`) na Visualização de Nós (`NodeViewModel::paste_special_items`) criando novas colunas independentes (`COPY_DUPLICATE`), clones ou espelhos, com opção de manter ou limpar keyframes (T7.6)

## 8. T8.4 · Node View e camadas (54)

- [x] **Add parent pegs to many layers (Ctrl+Shift+P):** `NodeViewModel::add_parent_peg(..., true)` e atalho `Ctrl+Shift+P` criam um Peg `<Nome>-P` por nó selecionado em um único passo de undo (T8.4)
- [x] **Connect nodes to a parent peg (Ctrl+P, Ctrl+Shift+P):** `Ctrl+P` cria um Peg pai compartilhado acima da seleção e `Ctrl+Shift+P` cria um Peg por nó, herdando pais de transformação existentes (T8.4)
- [x] **Enable (A) / Disable (D):** Atalhos separados `A` (ativar) e `D` (desativar) via `NodeViewModel::set_nodes_enabled` (T8.4)
- [x] **Add Drawing Layer dialog:** Popover `Adicionar camada de desenho...` na Node View (`add_drawing_node_ex`) com escolha Vetor (4 camadas de arte) ou Bitmap (`lullaby_raster_anim`), `Estender exposição` e `Adicionar Peg pai` (T8.4)
- [x] **Change layer and column colour:** Cor sincronizada entre Node View (`set_color`), Linha do tempo (`set_track_color`) e Xsheet (`set_column_color`, `get_layer_colors`) (T8.4)
- [x] **Default Track Colour:** Comandos `Cor padrão`, `Cor padrão da trilha` e `Cor padrão da coluna` na Node View, Linha do tempo e Xsheet (T8.4)
- [x] **Clone layers (Drawings Only / Drawings and Timing):** `Clonar: Desenhos e temporização` (`COPY_CLONE`) e `Clonar: Apenas desenhos` (`clone_drawings_only`, que exporta o sub-canvas de desenhos compartilhado com `Layer_Switch` e timing independentes) (T8.4)
- [x] **Set Properties for Many Layers dialog:** Popover `Definir propriedades de várias camadas...` (`set_properties_for_many`) alterando estado, modo de Composto, cor, opacidade e profundidade Z em lote em um passo de undo (T8.4)
- [x] **Layer type: Effect layer:** `XsheetModel::add_extra_columns()` inclui automaticamente parâmetros animáveis de camadas de efeito (`lullaby_node_params` e filtros) como colunas de função na Xsheet (T8.4)
- [x] **Add / rename / remove Node Library category:** Botões `+`, `✎` e `−` com popover inline no painel Biblioteca de Nós (`nodeview.custom_categories`) para criar, renomear e remover categorias próprias (T8.4)
- [x] **Add / remove nodes in custom category:** Menu de contexto por item na Biblioteca de Nós para adicionar ou remover nós em qualquer categoria personalizada (T8.4)
- [x] **Position Keyframe:** `LayerKeys::key_position` e comando `Animação > Adicionar keyframe de posição` (`add-keyframe-position`) criando keyframe apenas na posição (`transformation.offset` / `origin`) sem afetar rotação, escala ou inclinação (T8.4)
- [x] **Zoom In / Zoom Out / Centre on Selection / Show All Nodes:** Atalhos `+`/`-` (zoom), `O` (centralizar na seleção), `F` (mostrar todos) e `Shift+F` (enquadrar seleção) mais menu de contexto (T8.4)
- [x] **Show Selected Thumbnails / Hide All Thumbnails:** Atalho `T` (`action_toggle_selected_thumbs`) e comando `Ocultar todas as miniaturas` funcionando em nós de Desenho, Composto, Efeito, Cutter e Grupo (T8.4)
- [x] **Enable / Disable / Enable All / Disable All Others (nós):** `set_nodes_enabled`, `set_all_nodes_enabled` e `disable_other_nodes` no menu de contexto da Node View (T8.4)
- [x] **Copy and paste backdrops:** `copy_backdrop(index, false)` com `Ctrl+C`/`Ctrl+V` e opções `Copiar backdrop` / `Duplicar backdrop` no menu de contexto (T8.4)
- [x] **Groups in Node View (simple group and group with composite):** `Ctrl+G` agrupa (`group_selection`) e `Ctrl+Shift+G` agrupa criando automaticamente um Composto interno (`group_selection_with_composite`) (T8.4)
- [x] **Port names shown on click:** Clicar em qualquer porta exibe rótulo flutuante destacado com o nome da porta (`Transform In/Out`, `Image In/Out`, `Matte`, `Input N` ou nome da porta de grupo) (T8.4)
- [x] **Node types (Image/Generator, Transformation, Effect, Composite, Camera, Write, Display):** Catálogo e avaliador com `Read / Drawing`, `Colour-Card`, `Peg`, `Deformer`, efeitos (`Blur`, `Glow`, `Tone`, `Highlight`, `Drop Shadow`, `Retime`, `Loop`), `Composite`, `Camera`, `Write`, `Display`, `Waypoint` e `Note` (T8.4)
- [x] **Waypoints on cables:** `split_wire_at_waypoint` insere nó de junção `Waypoint` no meio do cabo preservando a porta do Composto e ramificando conexões com passagem transparente no Cobra (T8.4)
- [x] **Connect selected nodes to a Composite with Alt+click:** `Alt+clique` sobre um Composto/Efeito liga todos os nós selecionados da esquerda para a direita (`connect_selected_to_target`) (T8.4)
- [x] **Add nodes from the Node Library (search and categories):** Painel retrátil `Biblioteca` na Node View com busca em tempo real, categorias do Harmony e inserção por clique duplo ou menu (T8.4)
- [x] **Quick Insert history (last five nodes):** Histórico MRU dos últimos 5 nós inseridos (`nodeview.recent_nodes`) no topo do Quick Insert, na categoria `Recentes (últimos 5)` da Biblioteca e no submenu `Inserir > Recentes` (T8.4)
- [x] **Insert sub-menu by category:** Submenu `Inserir ▸` organizado por categorias no menu de contexto do fundo da Node View (T8.4)
- [x] **Add and connect Peg nodes manually (Ctrl+P):** `Ctrl+P` cria Peg pai compartilhado, arrastar fio liga portas e `Ctrl+clique` em duas portas conecta diretamente (T8.4)
- [x] **Adjust node thumbnails (size, resolution, background):** Popover `Configurações de miniaturas...` com tamanho (Pequeno/Médio/Grande), resolução (1x/2x/3x) e fundo (Xadrez/Escuro/Claro) persistidos nas configurações (T8.4)
- [x] **Set composite mode of one or several nodes:** `set_composite_mode` no submenu `Modo do Composto ▸ Pass-Through / Como Bitmap` e no popover `Definir propriedades de várias camadas...` (T8.4)
- [x] **Connect nodes (drag, Ctrl+click ports):** Conexão por arrasto de fio e por dois `Ctrl+cliques` em portas compatíveis com anel dourado de indicação na porta pendente (T8.4)
- [x] **Connect selected nodes to the same child or parent (Alt+click, Alt+Shift+click):** `Alt+clique` liga selecionados ao filho/Composto clicado e `Alt+Shift+clique` liga o nó clicado como Peg pai de todos os selecionados (T8.4)
- [x] **Copy and paste backdrops with contents:** `copy_backdrop(index, true)` e comandos `Copiar backdrop com conteúdo` / `Duplicar backdrop com conteúdo` duplicando backdrop e nós internos mantendo o layout relativo (T8.4)
- [x] **Cable Cutter keyboard shortcut and override:** Atalho configurável `K` (`nodeview.cable_cutter_key`) para alternar o Cortador de Cabos além do override `Ctrl+arrastar` (T8.4)
- [x] **Display node thumbnail (arrow on node):** Seta clicável `▸`/`▾` no cabeçalho de cada nó (`hit_thumb_toggle`) alternando a miniatura daquele nó individualmente (T8.4)
- [x] **Show / Hide Selected Thumbnails (T):** Tecla `T` alterna miniaturas para todos os nós selecionados (T8.4)
- [x] **Port tooltips (port name on click, connection info on hover):** Tooltip em todas as portas listando nome da porta e nós conectados ao passar o mouse + pílula flutuante ao clicar (T8.4)
- [x] **Enable nodes (A):** Tecla `A` dedicada para ativar nós selecionados e `D` para desativar (T8.4)
- [x] **Group Selection and Group Selection With Composite (Ctrl+G, Ctrl+Shift+G):** `Ctrl+G` agrupa, `Ctrl+Shift+G` agrupa com Composto interno e `Ctrl+Shift+U` desagrupa (T8.4)
- [x] **Hide / Show Node View Navigator:** Opção `Mostrar/Ocultar navegador` no menu de ações e menu de contexto (`nodeview.navigator_visible`) (T8.4)
- [x] **Move backdrop with or without its nodes (Alt):** Arrastar o backdrop move com os nós; `Alt+arrastar` chama `move_backdrop_only` movendo apenas o backdrop (T8.4)
- [x] **Move Nodes Between Groups (cut and paste):** `Ctrl+X` recorta nós/grupos e `Ctrl+V` dentro de outro grupo chama `move_items_to_group` (T8.4)
- [x] **Move nodes with mouse (snap to align):** Encaixe magnético horizontal e vertical ao arrastar nós com guias ciano tracejadas (`nodeview.snap_to_align`, ignorado com `Alt`) (T8.4)
- [x] **Move waypoints and nudge them:** `Shift+clique` seleciona múltiplos pontos de dobra nos cabos, arrasto move todos juntos e setas do teclado (`Shift` = passo maior) chamam `nudge_bends` (T8.4)
- [x] **Reset Pan / Reset Zoom / Reset View:** `1` redefine zoom para 100%, `Shift+1` redefine deslocamento e `Shift+R` redefine visualização completa (T8.4)
- [x] **Remove backdrop (with or without its nodes):** `Excluir backdrop (Del)` (`remove_backdrop`) e `Excluir backdrop e conteúdo` (`remove_backdrop_with_contents`) (T8.4)
- [x] **Search filter in Node Library (partial words, descriptions):** Busca multi-palavras parcial (`matches_search_tokens`) cobrindo nome, categoria, tipo, efeito e descrição na Biblioteca e no Quick Insert (T8.4)
- [x] **Order Node View Up / Down (arc layout):** Popover `Organizar Visualização de Nós...` (`order_nodes_layout`) com direção Para cima/Para baixo, curvatura de arco e espaçamentos horizontal/vertical (T8.4)
- [x] **Align Nodes Horizontally:** `Alinhar nós horizontalmente` e `Alinhar nós verticalmente` (`action_align`) no menu de seleção (T8.4)
- [x] **Note:** Nó de nota adesiva `Note` (`add_note_node` / `set_note_text`) com cartão amarelo multilinha e popover inline `Gtk::TextView` ao dar clique duplo (T8.4)
- [x] **Node Library view (categorias 3D, Combine, Deformation, Favorites, Filter, Generator, Group, Misc, Move, Output, Particle, Shading):** Painel Biblioteca de Nós com todas as categorias do Harmony, Favoritos, Recentes e categorias personalizadas (T8.4)
- [x] **Add Effects (Node Library / Insert menu):** Efeitos (`Blur`, `Glow`, `Tone`, `Highlight`, `Drop Shadow`, `Retime`, `Loop`) acessíveis na Biblioteca de Nós e no submenu `Inserir ▸` (T8.4)
- [x] **Node View command set:** Conjunto completo de comandos da Node View incluindo tecla `T` para miniaturas, nó `Read / Drawing`, `A`/`D`, `Ctrl+P`/`Ctrl+Shift+P`, `Ctrl+G`/`Ctrl+Shift+G`/`Ctrl+Shift+U` e `K` (T8.4)
- [x] **Move to Parent Group:** Comando `Mover para o grupo pai` (`move_items_to_parent_group`) no menu de contexto quando dentro de um subgrupo (T8.4)
- [x] **Node View Navigator (show, corner):** Navegador configurável com visibilidade e escolha dos 4 cantos (`nodeview.navigator_corner`: inferior esquerdo/direito, superior esquerdo/direito) (T8.4)
- [x] **Auto-rename Elements:** `NodeViewModel::rename_node` renomeia automaticamente o Peg pai `<Antigo>-P` para `<Novo>-P` ao renomear um Drawing quando `nodeview.auto_rename_elements` está ativo (T8.4)
- [x] **Default Pass Through Composite:** `add_node("composite")` e `add_composite` respeitam a opção `Composto Pass-Through por padrão` (`nodeview.default_pass_through_composite`, padrão ativo) (T8.4)

## 9. T6.5 · Mesclagem, máscaras e visibilidade (17)

- [x] **Transparency effect node:** Nó `Transparency` no catálogo da Node View (`effect_type = "transparency"`, opacidade padrão 0,5 animável + porta de máscara universal) (T6.5)
- [x] **Composite output behaviour (As Bitmap, As Seamless Bitmap, Pass-Through):** Modos `Pass-Through`, `Como Bitmap` e `Como Bitmap sem emendas` (`seamless_bitmap`, composição conjoint-over sem costura em bordas anti-aliased) no avaliador Cobra e na Node View (T6.5)
- [x] **Composite modes (Pass-Through, As Bitmap, As Seamless Bitmap):** Submenu `Modo do Composto` e popover `Definir propriedades de várias camadas` com os três modos (`passthrough`, `bitmap`, `seamless_bitmap`) (T6.5)
- [x] **Composite output Z port:** Porta dedicada `Saída Z` (`kind = "z"`, porta 1) no Composto e `Entrada Z` em Compostos e Drawings para propagar a profundidade Z frontal pelo grafo (T6.5)
- [x] **Visibility:** Nó `Visibility` no catálogo e no avaliador Cobra com chaves separadas `Display in OpenGL View` (preview interativo) e `Soft Render` (render final), compatível também com cenas importadas do Harmony (T6.5)
- [x] **Matte port on effects:** Porta rosa de Máscara (porta 1) universal em todos os efeitos (`Blur`, `Radial Zoom Blur`, `Glow`, `Transparency`, `Blending`, `Matte Blur`, `Matte Resize`, `Colour-Override`, `Tone`, `Highlight`, `Drop Shadow`) com mix linear `TaskNodeMatteMix` livre de halos (T6.5)
- [x] **Invert Matte (matte icon double-click):** Clique duplo na porta/ícone de Máscara de Cutter, Drawing ou qualquer efeito alterna `Invert Matte` (`toggle_cutter_inverted`) com indicador visual escuro no pino (T6.5)
- [x] **Add Matte Drawing to Effect (Timeline Matte param):** Parâmetro `matte_layer` em `Layer_LullabyNodeParams` e submenu `Desenho de máscara` na Linha do tempo e na Node View (`set_effect_matte_layer`) permitindo escolher um Drawing como máscara sem fio extra (T6.5)
- [x] **Matte port of a Drawing node:** Porta de Máscara diretamente no topo do nó `Drawing` (`image_in_count = 1`) com recorte e inversão nativos no avaliador Cobra (T6.5)
- [x] **Radial zoom blur around isolated area (matte):** Nó `Radial Zoom Blur` (`TaskNodeRadialZoomBlurSW`) com `Focal Point`, `Radius` e isolamento por máscara (porta Matte ou `matte_layer`) (T6.5)
- [x] **Blending:** Nó `Blending` (`TaskNodeBlendExSW`) no catálogo da Node View com 19 modos Harmony, opacidade animável e suporte a porta de máscara (T6.5)
- [x] **Blending › Modos Multiply, Screen, Overlay, Hard Light, Soft Light, Difference, Add, Subtract, Divide:** Todos implementados deterministicamente em `TaskNodeBlendExSW` e verificados por teste de render Cobra (T6.5)
- [x] **Blending › Modos Colour, Hue, Saturation, Luminosity:** Modos HSL completos implementados em `TaskNodeBlendExSW` e verificados por teste de render (T6.5)
- [x] **Blending › Modos Erase, Invert, Replace:** Modos `Erase`, `Invert` e `Replace` implementados em `TaskNodeBlendExSW` e verificados por teste de render (T6.5)
- [x] **Shadow › Multiplicative / Use Source Colour:** Parâmetros `multiplicative` (mesclagem Multiply da sombra sobre o personagem) e `use_source_color` no nó `Drop Shadow` (e `multiplicative` no `Tone`) (T6.5)
- [x] **Drawing › Depth:** Profundidade Z por `z_depth` da camada, ordem de portas do Composto e substituição via porta `Entrada Z` ligada à `Saída Z` de um Composto (T6.5)
- [x] **Toggle Inverted by double-click on Matte icon:** Clique duplo direto sobre o pino rosa de máscara na Node View alterna a inversão em Cutter, Drawing e todos os efeitos (T6.5)

## 10. T6.6 · Biblioteca de efeitos (47)

- [x] **Turbulence:** A camada Noise Distort do Synfig faz distorção por ruído; não é um nó da Node View
- [x] **Turbulence › Noise Type (Perlin, Simplex, Sinusoidal, Sub Scaling, Rocky, Small Bumps):** Noise Distort do Synfig tem alguns tipos de ruído (Random, Smooth, Cosine, Spline, Cubic); nem todos
- [x] **Turbulence › Amount, Frequency, Offset, Seed, Evolution, Complexity, Gain, Sub Scaling:** Noise Distort tem deslocamento, tamanho, semente, detalhe e animação (speed)
- [x] **Effects (categorias):** Blur, Glow, Drop Shadow, Tone, Highlight e Colour-Override (T4.4); biblioteca completa é T6.6
- [x] **Matte Animation (animate points and contours):** Animar vértices de região ou contorno com a ferramenta Transform do Synfig; sem nó gerador
- [x] **Define Matte Point mode:** Alças de spline do Synfig
- [x] **Add Matte Point:** Inserir vértice na spline do Synfig; não vira keyframe em todos os pontos automaticamente
- [x] **Remove matte points:** Apagar vértice na spline do Synfig
- [x] **Feathered output (inner/outer gradient):** Feather uniforme nas regiões do Synfig; sem gradiente entre dois contornos
- [x] **Colour-Override node:** Existe (T4.4) com troca por hex e por paleta exportada; falta editor e modos (T6.6)
- [x] **New RGB Only / New Alpha Only / New RGBA modes:** Troca de cor por hex; alfa separado não (T6.6)
- [x] **Apply texture to drawing (Colour Curves, Cutter, Blending Multiply):** Possível na pilha do Synfig com blend Multiply; nó Blending em T6.5
- [x] **Blur direction presets / focus control:** Origem do Radial Blur tem alça; direcional em T6.6
- [x] **Random Fill for texture shake:** Conversor Random do Synfig pode animar um parâmetro; sem textura para animar
- [x] **Highlight › Blur Type Radial:** O efeito tem raio de desfoque; o tipo Radial como escolha não existe
- [x] **Highlight › Invert Matte / Use Matte Colour:** Inverted existe; usar a cor da máscara não confirmado
- [x] **Tone › Blur Type e Directional Falloff:** Só raio de desfoque; direcional é a T6.6
- [x] **Tone › Multiplicative / Colour / Use Matte Colour:** Cor e intensidade existem; multiplicativo não
- [x] **Colour Fade:** Colour-Override (T4.4) troca cores e paleta, mas sem a transição animada por Fade (T6.6)
- [x] **Blur-Box:** A camada Blur do Synfig tem tipo Box; o nó Blur da Node View tem só raio
- [x] **Blur-Radial-Zoom:** A camada Radial Blur do Synfig faz isso; nó na Node View é a T6.6
- [x] **Bloom:** O nó Glow faz halo luminoso; limiar de luminância, gama e saída em tons de cinza não existem (T6.6)
- [x] **Blur-Gaussian › Horizontal e Vertical Blurriness:** A camada Blur do Synfig tem tamanho em X e Y; o nó da Node View tem um raio só
- [x] **Blur-Radial-Zoom › Focus (ponto de foco animável):** A camada Radial Blur do Synfig tem origem animável
- [x] **Colour Fade › Whole Palette Overrides e Individual Colour Overrides:** Colour-Override troca por hex e por paleta (T1.1); modos de alfa e de invisível não
- [x] **Colour-Scale:** A camada Color Correct do Synfig tem matiz, brilho e gama; multiplicador por canal não
- [x] **Contrast:** Camada Color Correct do Synfig (contraste); sem nó na Node View (T6.6)
- [x] **Gamma:** Camada Color Correct do Synfig tem gama; sem nó na Node View (T6.6)
- [x] **Gamma › RGB, Red, Green, Blue e Alpha Gamma:** Color Correct do Synfig tem um gama único; separado por canal não
- [x] **Grain:** Dá para fazer com a camada Noise Gradient do Synfig e mesclagem; sem nó (T6.6, grão)
- [x] **Grain › Noise, Smooth, Random at Each Frame, Seed Value:** Noise Gradient do Synfig tem semente e velocidade; sem nó (T6.6)
- [x] **Greyscale:** Mesclagem Saturation do Synfig dá efeito parecido; sem nó na Node View (não confirmado)
- [x] **Hue-Saturation:** Camada Color Correct do Synfig tem ajuste de matiz e brilho; sem nó na Node View (T6.6)
- [x] **Motion-Blur-Legacy:** A camada Motion Blur do Synfig faz desfoque por tempo; sem nó na Node View
- [x] **Motion-Blur-Legacy › Number of Frames in Trail, Samples, Fall-off Rate, Use Mirror on Edges:** Motion Blur do Synfig tem alcance de tempo e amostras
- [x] **Motion Blur:** A camada Motion Blur do Synfig; sem nó na Node View e sem porta de movimento
- [x] **Motion Blur › Duration, Samples per Frame, Fall-off Rate, Preroll Motion:** Motion Blur do Synfig tem duração e amostras
- [x] **Colour-Card:** A camada Solid Color do Synfig faz o preenchimento; não existe como nó na Node View
- [x] **Drawing › Turn Before Alignment / Flip Horizontal / Flip Vertical:** Espelhar existe nas transformações do Synfig e na cópia espelhada (T6.1); girar 90 graus antes de alinhar não
- [x] **Drawing › Antialiasing Quality e Exponent:** Camadas vetoriais do Synfig têm antialias ligado ou desligado; sem níveis
- [x] **Drawing › Texture Filter (Bilinear, Nearest, Nearest Filtered):** A camada de imagem do Synfig tem interpolação (vizinho, linear, cosseno, cúbica)
- [x] **Gradient:** As camadas Linear Gradient e Radial Gradient do Synfig fazem isso; não existe como nó na Node View
- [x] **Grid:** O Synfig tem grade e guias na tela; não como nó renderizável
- [x] **Turbulent Noise:** A camada Noise Gradient do Synfig gera ruído; sem tipos, evolução e complexidade como a do Harmony (T6.6)
- [x] **Turbulent Noise › Noise Type, Frequency, Evolution, Complexity, Gain, Sub Scaling:** Noise Gradient do Synfig tem tamanho, detalhe, semente e velocidade; sem tipos (T6.6)
- [x] **Brightness-Contrast:** Camada Color Correct do Synfig tem brilho e contraste; sem nó na Node View (T6.6)
- [x] **Cross dissolve and fade:** Camada Opacity animada; sem transição pronta

## 11. T6.7 · Nós de transformação (17)

- [x] **Offset:** O Peg posiciona a raiz do deformador; um nó Offset próprio não existe
- [x] **Camera Quake node (camera shake):** Conversor Random do Synfig na posição e no ângulo dá tremor com semente; sem nó pronto
- [x] **Quake amplitude function:** Dá para animar o parâmetro do conversor Random com waypoints
- [x] **Colour-Card › Offset Z / ordem à frente ou atrás:** Ordem de camadas do Synfig; sem Z real
- [x] **Apply Image Transformation:** Apply-Peg-Transformation (T4.4) aplica a transformação do Peg na imagem; a versão de imagem sem recorte não existe
- [x] **Quadmap:** A camada Warp (perspectiva por quatro pontos) do Synfig faz isso; como nó e transformação do rig é a T6.7
- [x] **Quadmap › Pontos animáveis (separados ou em caminho 2D):** A camada Warp do Synfig tem pontos animáveis
- [x] **Quake:** O Synfig anima com o valor Random (ruído) aplicado à translação; não há nó pronto
- [x] **Quake › Hold Time, Interpolate, Move Amplitude, Apply on X/Y/Z, Rotation Amplitude, Random Seed:** O valor Random do Synfig tem semente, velocidade e suavização
- [x] **Shake:** O valor Random do Synfig dá tremor animado; sem nó e sem oitavas
- [x] **Shake › Frequency, Octaves, Multiplier, Random Seed:** Random do Synfig tem semente e velocidade; oitavas não
- [x] **Shake › Amplitude por eixo (posição X, Y, Z e rotação X, Y, Z) e Pivot:** Amplitude de posição e ângulo em 2D pelo valor Random; X e Y de rotação e Z não
- [x] **Shake › Steps:** Interpolação constante e velocidade do Random do Synfig
- [x] **Transform-Loop:** A camada e o valor Time Loop do Synfig repetem animação; sem Ping-Pong e Repeat and Offset prontos
- [x] **Transform-Loop › Automatic Range Detection e Range (Start e End):** Time Loop do Synfig tem início, fim e duração
- [x] **Transform-Loop › Loop Type (Repeat, Ping-Pong, Repeat and Offset):** Time Loop do Synfig repete e tem opção de ping-pong; somar o deslocamento não
- [x] **Camera shake:** Conversor Random aplicado à câmera do plugin camera-rig; sem efeito pronto

## 12. T6.8 · Deformadores completos (24)

- [x] **Envelope tool (grade de pontos):** Camada Curve Deformer (T3.3) e deformador na tela (T5.3); sem grade de pontos
- [x] **Modos Automatic, Bone, Curve, Envelope, Game Bone, Free Form e Shape Aware:** Ferramenta Deformer cria curva (T5.3) e Skeleton cria osso; envelope, Free Form e Shape Aware são T6.8
- [x] **Show All Manipulators / Show All Regions of Influence:** Modo de ajustar o repouso do deformador (T5.3); sem zona de influência
- [x] **Create Group when Creating a New Deformation Rig:** Deformador criado na Node View com nó deformer próprio (T5.3)
- [x] **Curve handle modifiers (independent handle, offset following points):** Tangentes do Synfig podem ser divididas ou unidas; sem os modificadores do Harmony
- [x] **Select multiple deformation points and lasso:** Seleção múltipla de alças do Synfig; sem laço próprio para pontos do deformador
- [x] **Show Selected Deformation Chain and Hide All Others:** As alças aparecem com o nó selecionado; sem os botões de mostrar e ocultar cadeias
- [x] **Rigging tool (Deformation toolbar):** Ferramenta Deformer só faz curva (T5.3); os outros tipos são T6.8
- [x] **Create Bone / Game Bone chain with radius per joint:** Ferramenta Skeleton do Synfig cria ossos; sem raio por junta. T6.8
- [x] **Create Curve chain (click and drag Bezier handles):** A ferramenta cria por cliques e a tangente é editada depois (T5.3)
- [x] **Add deformation nodes from the Node Library:** Deformador criado pela ferramenta Deformer ou pelo importador do Harmony; não vem do catálogo do Node View
- [x] **Kinematic Output in Timeline (Insert menu):** Comando no menu de contexto do deformador no Node View; não está na Timeline
- [x] **Two deformers in sequence (deformation over deformation):** Alças aproximadas com dois deformadores em cadeia (T5.6); exatas na T6.8
- [x] **Region of influence (radius, transversal, longitudinal):** A camada de curva tem largura de influência perpendicular (width). T6.8
- [x] **Add articulation to Bone chain (Alt-click):** Osso filho criado pelo Synfig (Criar Osso Filho); sem inserir no meio
- [x] **Bone deformer:** Camada Skeleton Deformation do Synfig; sem raio de junta nem região de influência. T6.8
- [x] **Kinematic Output:** Attach Drawing to the Tip (T5.6) segue a ponta da curva; qualquer ponto da curva é a T6.8
- [x] **Point Kinematic Output:** T5.6 segue só a ponta da curva; ponto livre, giro por ângulo e escala são T6.8
- [x] **Bone:** Synfig tem camadas de esqueleto e deformação por esqueleto; osso como nó da Node View é a T6.8
- [x] **Bone › Rest e Deform parameters (offset, raio, ângulo, bias, comprimento):** Esqueleto do Synfig tem origem, ângulo e comprimento; raio e bias não
- [x] **Bone › Region of Influence:** Esqueleto do Synfig usa pesos por ponto; elipse não existe (T6.8)
- [x] **Curve › Region of Influence (elipse e Influence Fade Radius):** A camada tem largura de influência (width); elipse com raios separados e fade não existem
- [x] **Deformation Root › Quality (Low a Extreme):** Parâmetros subdivisions e cross_subdivisions da camada de curva
- [x] **Glue:** Auto-Patch (T5.4) cobre o caso comum da junta; tensão e tipo de junta (curva, linha, canto) não existem

## 13. T8.15 · IK e esqueleto (8)

- [x] **Inverse Kinematics tool (IK Manipulation):** Valuenode `lullaby_ik2`, solver FABRIK de cadeia longa (`lullaby_ik_fabrik`), ação `Create IK` para 2 ou N ossos e modo *IK Manipulation* na ferramenta de Esqueleto (`StateBone`)
- [x] **IK Nail (lock position):** Valuenode `lullaby_ik_nail`, nó `ik_nail` no Node View (`Insert IK Nail`) e botão *Toggle IK Nail* para prender qualquer osso, peg ou peça em coordenadas de mundo
- [x] **IK Manipulation / Apply IK Constraints / Edit Min/Max Angle / Bone Editing:** Seletor de modos na ferramenta de Esqueleto (*Bone Editing*, *IK Manipulation*, *Edit Min/Max Angle*, *Edit Skeleton Rest-Pose*) e alternância *Apply IK Constraints*
- [x] **Skeleton Bone properties (ângulo, comprimento, Local Skew, escala, Rest-Pose, Chain to Parent):** Nó `skeleton_bone` com ângulo, comprimento, *Local Skew*, escala X/Y, *Rest-Pose* e *Chain to Parent* completos
- [x] **Skeleton Controller (bind bones to rig):** Nó `skeleton_controller` na Biblioteca e no Node View com tabela de vínculos ligando múltiplos nós do rig aos ossos do esqueleto
- [x] **Bind / Update / Delete bone binding:** Ações em lote *Bind Selected Nodes to Skeleton*, *Update Bone Bindings* e *Delete Bone Bindings* em passo único desfazível (`NodeViewModel` + menu do Node View)
- [x] **Edit Skeleton Rest-Pose:** Modo dedicado *Edit Skeleton Rest-Pose*, *Apply Current Pose as Rest-Pose* e *Reset to Rest-Pose* na ferramenta de Esqueleto e no Node View
- [x] **IK Min/Max Angle Constraint Weight:** Peso de restrição (`constraint_weight`, 0..1) e limites *Min/Max Angle* em `lullaby_ik2`, `lullaby_ik_fabrik` e `skeleton_bone`, impedindo joelhos de dobrar ao contrário

## 14. T6.9 · Controles dentro do rig (20)

- [x] **Function Wizard (Master Controller: checkbox, slider, point2d):** Nó nativo `master_controller` com modos `checkbox`, `slider` e `point2d`, `mc_configure_function_set_value` e popover *Master Controller Wizard* no Node View + modo `checkbox` no plugin Controles
- [x] **Interpolator Controllers dialog (Setup Mode, poses, Train Nearest):** Popover *Master Controller Wizard* com *Setup Mode* (`mc_set_setup_mode`), banco de poses e *Apply to Controller (Train Nearest)* (`mc_apply_to_controller`)
- [x] **Slider Wizard:** `mc_configure_slider` e *Master Controller Wizard* com banco de poses, *Invert*, *Horizontal* e limites configuráveis (também no plugin Controles)
- [x] **Grid Wizard:** `mc_configure_grid` com grade N×M, *Grid Center*, *Grid Cell Size*, *Show Grid Lines*, *Interpolate Grid* e rótulo configurável
- [x] **Filter Attributes:** `mc_learn_poses_from_timeline(..., filter_attributes=True)` e `mc_filter_unchanged_targets` filtram automaticamente parâmetros estáticos que não variam entre as poses
- [x] **Function Wizard: Set Value (slider or 2D point):** `MC_INTERP_SET_VALUE` liga checkbox, slider ou 2D point a uma lista de caminhos alvo (`target_paths`) e atributo escolhido (`tx`, `ty`, `pos`, `angle`, `scale`, `opacity`)
- [x] **Grid 2D Interpolator:** Interpolação bilinear N×M nativa dentro do rig (`master_controller`) somando delta aditivamente sem apagar a animação de base
- [x] **Multi-Point Blend Interpolator:** Interpolação 2D por posições livres (pesos Shepard/RBF em `MC_INTERP_MULTIPOINT`) dentro do rig sem apagar animação
- [x] **Slider Interpolator:** Interpolação 1D aditiva (`MC_INTERP_SLIDER`) somando o ajuste por cima dos keyframes existentes
- [x] **Slider Timeline Interpolator:** Modo `MC_INTERP_TIMELINE` (`timeline_start..timeline_end`) no nó `master_controller` e modo Time Loop 0s no plugin Controles
- [x] **Apply to Controller (Auto-Create Position, Train Nearest):** `mc_apply_to_controller` e `mc_train_pose` atualizam a pose mais próxima (*Train Nearest*) ou criam nova posição (*Auto-Create Position*)
- [x] **Slider widget:** Widget *Slider* nativo (`master_controller`, `SliderWidget` na API Python) e alça em caixa fixa no plugin Controles
- [x] **2D Point widget:** Widget *2D Point* nativo (`master_controller`, `Point2DWidget` na API Python) e joystick/grade no plugin Controles
- [x] **Scripting API for widgets (signals, onFrameChanged, node paths):** API Python `lullaby.Widget`, `SliderWidget`, `Point2DWidget`, `CheckboxWidget`, `GridWidget`, `Signal`, `lullaby.onFrameChanged` e `lullaby.resolve_node_path`
- [x] **Script Editor, Message Log and Script Debugger:** `Dock_PythonConsole` com editor, *Message Log* (`lullaby.log_message`), campo de *Breakpoints* e *Script Debugger* (`PythonEngine::debug_exec` com `sys.settrace`)
- [x] **Rig structure paths (controller inside character group):** Caminhos relativos (`./Head`, `./Mouth`) resolvidos dentro do grupo do personagem; `duplicate_rig_group` duplica o rig inteiro mantendo controles independentes
- [x] **Master Controller:** Nó `master_controller` na Biblioteca de Nós, avaliação aditiva nativa no grafo Cobra e importação sem avisos de `MasterController` em `harmony_import.py`
- [x] **Master Controller › Slider, 2D Point, 2D Line Display:** Todos os 4 modos de exibição de widget (`Slider`, `2D Point`, `Checkbox`, `2D Line Display`) no nó `master_controller` e na Biblioteca de Nós
- [x] **Master Controller › Grid Wizard (Interpolate Grid, Show Grid Lines, limites, rótulo):** Parâmetros `interpolate_grid`, `show_grid_lines`, `min_x/max_x/min_y/max_y`, `grid_center`, `cell_size` e `mc_label` completos
- [x] **Master Controller › Slider Wizard (Invert, Horizontal, interpolação):** Parâmetros `invert`, `horizontal`, intervalo e interpolação no nó `master_controller` e no popover do Node View

## 15. T6.10 · Saídas, cache e desempenho (14)

- [x] **Display node and Global Display toolbar:** Seletor *Global Display* na barra do Node View (`Display All` ou qualquer nó `display` individual) ligado a `active_display` no grafo
- [x] **Composite / Display / Drawing / Group / Peg / Parent Peg:** Todos os nós estruturais completos na Biblioteca (`Output`, `Combine`, `Move`, `Generator`) com múltiplos Displays
- [x] **Add Display node:** `NodeViewModel::add_display_node` e entrada `Display` na categoria `Output` da Biblioteca de Nós com troca instantânea entre múltiplos Displays
- [x] **Preview Resolution (1:1 até 1:32):** Frações exatas do Harmony (`1:1`, `1:2`, `1:4`, `1:8`, `1:16`, `1:32`) no seletor da barra e em `PreviewCacheManager`
- [x] **Progressive Render Preview:** Modo explícito `progressive_preview` (passos progressivos `1:8 -> 1:4 -> 1:2 -> 1:1`) no gerenciador de cache e popover de desempenho
- [x] **Write:** Nó nativo `write` na Biblioteca (`Output`), no avaliador DAG e na importação Harmony, renderizando passes separados em sequência PNG
- [x] **Multi-Layer Write:** Nó nativo `multi_layer_write` com múltiplas entradas de imagem e `pass_names`, exportando cada passe separadamente em um único comando
- [x] **Scale-Output:** Nó nativo `scale_output` na Biblioteca (`Output`), no DAG Cobra e na importação Harmony
- [x] **Scale-Output › Resolution Name / Custom Resolution:** Presets `HDTV 1080p`, `HDTV 720p`, `4K UHD`, `2K DCI`, `NTSC`, `PAL`, `Square 1080` e `Custom Resolution` (`custom_width` × `custom_height` + `keep_aspect`)
- [x] **Render Write Nodes dialog (local, farm, chunks):** Popover GTK 4-compatível *Render Write Nodes* e `NodeViewModel::render_write_nodes` com modos *Local*, *Chunks* e *Farm* (manifesto JSON)
- [x] **Preview Manager / Preview Resolution:** `PreviewCacheManager` gerenciando resolução de prévia (`1:1..1:32`), cache de Composite no preview e limpeza de cache
- [x] **Camera View Performance Report:** Profiler por nó (`std::chrono::steady_clock` em microssegundos + acerto de cache) em `Layer_LullabyNodeGraph`, `NodeViewModel::get_performance_report` e popover de desempenho
- [x] **Playback caching (Enable, size):** Cache LRU de reprodução (`set_playback_cache_enabled`, `set_playback_cache_max_mb`) garantindo reprodução fluida >24 fps no preview
- [x] **Render View image cache (RAM percentage and disk path):** Configuração de porcentagem de RAM (`ram_percent`) e diretório de cache em disco (`disk_cache_path`) com spill e releitura automática

## 16. T8.6 · Pincel e lápis (46)

- [x] **Pen Stabilizer Mode (Off, Average...) e Pen Stabilizer Distance:** `PenStabilizer` (`Off`, `Average`, `Weighted`, distância `0..100`) em `BrushManager` integrado ao `StateStroke`, `StateDraw` e `StateBrush`
- [x] **Edit Pencil Lines dialog:** Popover GTK 4-compatível *Edit Selected Pencil Lines* + `PencilEditEngine::batch_edit_pencil_lines` editando espessura, opacidade, textura e estêncil em lote com Undo
- [x] **Pen Pressure Feel dialog:** `PressureCurve` ajustável (`Linear`, `Soft`, `Hard`, `Custom`, ganho baixo/alto, saída mín/máx) no popover *Pen Pressure Feel*
- [x] **Eraser size, roundness, angle, tilt and pen rotation:** Aba *Erasers* na Brush Tool + `EventMouse` capturando `GDK_AXIS_XTILT`/`YTILT`/rotação aplicados dinamicamente a pincel e borracha no `libmypaint`
- [x] **Distortion of textured strokes by Contour Editor, Envelope or Perspective:** `PencilEditEngine::distort_stroke_quad` (homografia projetiva / envelope bilinear) + edição direta na spline recalculando os carimbos de `lullaby_textured_outline`
- [x] **Stabilizer distance (0 to 100):** Controle contínuo `0..100` de distância do estabilizador em tempo real no vetor (`StateStroke`/`StateDraw`) e no bitmap (`StateBrush`)
- [x] **Pencil Centerline and Contour Smoothing:** Controles separados *Centerline Smoothing* e *Contour Smoothing* (`StrokeSmoother::smooth_centerline` e `smooth_contour`) no Draw Tool
- [x] **Pencil Retouch tool:** Width Tool evoluída com `PencilEditEngine::retouch_bline_layer`, pressão da caneta e suavização por passada
- [x] **Pencil Retouch modes (Increase, Decrease, Replace, Smooth):** Os 4 modos (`Increase`, `Decrease`, `Replace`, `Smooth`) selecionáveis na barra de opções do Width/Retouch Tool
- [x] **Pencil Retouch: Retouch Radius and Control Points Smoothing:** Raio de retoque + controle *Control Points Smoothing* suavizando vértices da spline dentro do raio
- [x] **Pencil line textures:** Paleta de texturas de lápis em `BrushManager` ligada ao seletor *Pencil Texture* do Draw Tool e à camada `lullaby_textured_outline`
- [x] **Add Pencil Line Texture (import PNG, TGA, TIF, PSD, SGI):** `BrushManager::import_texture_file` e `is_supported_texture_extension` validando e importando PNG, TGA, TIF/TIFF, PSD e SGI para a biblioteca de texturas
- [x] **Draw with Pencil Textures (select texture, then draw):** Seletor *Pencil Texture* no Draw Tool aplica imediatamente a textura escolhida a cada novo traço
- [x] **Textured vector brush:** `Layer_LullabyTexturedOutline` com ponta dupla (`dual_tip_enabled`, `dual_tip_filename`, `dual_tip_scale`) e textura de papel (`paper_texture_filename`)
- [x] **Roundness:** Parâmetro `roundness` (`0.05..1.0`) no traço vetorial texturizado (`Layer_LullabyTexturedOutline`) e na borracha/pincel bitmap
- [x] **Angle:** Parâmetro `angle` (`Angle`) no traço vetorial texturizado e no pincel/borracha bitmap
- [x] **Pen Tilt Sensitivity:** `EventMouse`/`EventStroke` levando `tilt_x`/`tilt_y` até `Layer_LullabyTexturedOutline` (`pen_tilt_sensitivity`) e `libmypaint`
- [x] **Angle Function (Constant, Heading, Azimuth, Twist):** Enum `angle_function` (`Constant`, `Heading`, `Azimuth`, `Twist`) avaliado por carimbo em `Layer_LullabyTexturedOutline`
- [x] **Centerline Smoothing:** `StrokeSmoother::smooth_centerline` com controle dedicado `0..100` no Draw Tool
- [x] **Contour Smoothing:** `StrokeSmoother::smooth_contour` com controle dedicado `0..100` no Draw Tool
- [x] **Paper Texture (scale, Additive, Aligned):** `paper_texture_filename` (imagem ou papel procedural `paper:rough`, `paper:canvas`, `paper:watercolor`), `paper_scale`, `paper_additive` e `paper_aligned` em `Layer_LullabyTexturedOutline`
- [x] **Antialiasing toggle:** Parâmetro `antialiasing` alternando amostragem bilinear vs vizinho mais próximo na camada texturizada e no pincel bitmap
- [x] **Brush presets:** `BrushManager` gerenciando presets de Vector Brush, Pencil, Bitmap Brush e Eraser com persistência em disco
- [x] **Create Brush Preset:** Botão *Save Preset* na Brush Tool (gravando `.myb` v3 real via `write_myb_v3_file`) e *Save New Preset* no popover de propriedades do Draw Tool
- [x] **Update Brush Preset:** Botão *Update Preset* regravando o `.myb` v3 selecionado + `BrushManager::update_preset`
- [x] **Brush preset display (small thumbnail, large thumbnail, stroke view):** Seletor `BrushDisplayMode` (`Small Thumbnail`, `Large Thumbnail`, `Stroke View`) na aba *Brushes*
- [x] **Eraser presets (select, create, update, rename, delete, display):** Aba dedicada *Erasers* na Brush Tool com criar, atualizar, renomear, apagar e selecionar presets de borracha (`PRESET_ERASER`)
- [x] **Brush tips library (add, rename, delete, display, export, import):** `BrushManager` com biblioteca completa de pontas (`add_tip`, `import_texture_file`, `rename_tip`, `delete_tip`, `export_tip`, `list_tips`)
- [x] **Brush and Pencil presets / properties:** Popover *Brush & Pencil Properties* integrando todos os presets, texturas e parâmetros no Tool Options
- [x] **Textured Bitmap Brush:** Camada raster animada + `StateBrush` com `libmypaint` recebendo pressão, inclinação, rotação e estabilizador
- [x] **Brush Properties (Maximum Size, Flow, Opacity):** `min_size`, `max_size`, `flow`, `min_opacity` e `max_opacity` em `Layer_LullabyTexturedOutline` e no popover de propriedades
- [x] **Drawing Options (Draw Behind, Auto Fill, Stencil Brush, Overlay e Repaint Brush mode):** Seletor *Drawing Option* (`Normal`, `Draw Behind`, `Auto Fill`, `Stencil Brush`, `Overlay`, `Repaint Brush`) aplicado diretamente em `StateDraw_Context::new_bline`
- [x] **Brush Properties dialog › Tip (tipo sólido ou texturizado, biblioteca de pontas, tamanho mínimo e máximo, forma, dureza, espaçamento):** Controles de ponta sólida/texturizada, biblioteca, `min_size`/`max_size`, `roundness`, `hardness` e `spacing` no popover de propriedades
- [x] **Brush Properties dialog › Randomness (tamanho, ângulo, espaçamento, quantidade, deslocamento):** `size_jitter`, `angle_jitter`, `spacing_jitter`, `count_per_stamp`, `count_jitter`, `scatter`, `offset_x`, `offset_y` no core e no popover
- [x] **Brush Properties dialog › Transparency (antialiasing, fluxo, opacidade mínima e máxima):** `antialiasing`, `flow`, `min_opacity`, `max_opacity` e `opacity_by_pressure`
- [x] **Pencil Properties dialog › Size and Smoothness, Opacidade e Pressure:** Tamanho mín/máx, suavização de linha central/contorno, opacidade por pressão e curva de pressão
- [x] **Pencil Properties dialog › Texture (paleta de textura de lápis):** Paleta editável de texturas de lápis (`list_pencil_textures`, adicionar/importar/renomear/apagar) no Draw Tool
- [x] **Pencil Editor properties (Maximum, Minimum, presets, texturas de lápis):** `BrushPreset` + `EditPencilLinesParams` com espessura mín/máx, presets e texturas de lápis
- [x] **Pump / Deflate Pencil Pressure:** `PencilEditEngine::pump_deflate_pencil_pressure` (global ou por raio) com botões *Pump Pressure (+20%)* e *Deflate Pressure (-20%)* no Draw Tool e Width Tool
- [x] **Pencil Selection (espessura máxima e mínima, Pencil Line Shape, Pencil Stencils, textura):** `PencilLineShape` (`Round`, `Flat`, `Bevel`), 6 *Pencil Stencils* (`Uniform`, `Taper Both Ends`, `Taper Start`, `Taper End`, `Calligraphy`, `Swell Middle`) e textura selecionável
- [x] **Animate Pencil Line Texture:** Parâmetro `animate_texture` em `Layer_LullabyTexturedOutline` com `set_time_vfunc` (mantendo zero tremor quando desligado)
- [x] **Animate Pencil Line Texture › Random Seed e Offset Types:** `texture_offset_type` (`Fixed`, `Per Drawing`, `Random Seed`, `Scroll Along Curve`) + `seed` configurável
- [x] **Default Texture Pixel Density for Vector Drawings:** Preferência global `default_texture_pixel_density` aplicada a `texture_pixel_density` em novos traços texturizados
- [x] **Auto Save Pencil Styles:** Preferência `auto_save_pencil_styles` persistida nas configurações e na biblioteca de pincéis
- [x] **Pencil Lines Opacity default:** Preferência `default_pencil_opacity` aplicada aos novos traços de lápis
- [x] **Default Canvas for Bitmap Layers:** Preferência `default_bitmap_canvas_percent` (`25%..400%`) aplicada na criação de novas camadas bitmap em `StateBrush_Context::find_or_create_layer`

## 17. T8.7 · Ferramentas de linha e forma (25)

- [x] **Alt to connect stroke ends to nearby artwork:** `ContourSnapper::connect_stroke_ends` e modificador `Alt` no `StateBLine` conectam pontas do traço ao contorno mais próximo
- [x] **Tool colour swatches (Brush, Paint, Pencil):** `ToolColorSwatches` com amostras independentes para *Brush*, *Paint* e *Pencil* integradas ao `Widget_Defaults`
- [x] **Link and unlink tool colour swatches:** Botão *Link* em `Widget_Defaults` vincula ou desvincula as amostras de cor entre as ferramentas
- [x] **Contour Editor: multi-point selection (lasso, Shift):** `VectorEditTools::select_points_in_lasso` (laço poligonal + `Shift` aditivo) + seletor *Lasso* no `StateNormal`
- [x] **Contour Editor: Show Contour Editor Control (scale and rotate selected points):** `VectorEditTools::transform_selected_points` + opção *Show Contour Editor Control* no popover do `StateNormal`
- [x] **Centerline Editor tool:** `VectorEditTools::convert_contour_to_centerline` extraindo linha central com largura variável a partir de contornos fechados de pincel + botão *Convert to Centerline*
- [x] **Pencil Editor: add width points with Ctrl and move both sides with Shift:** `VectorEditTools::add_width_point` e `adjust_width_sides` (lado independente ou simétrico com `Shift`)
- [x] **Perspective tool:** `VectorEditTools::apply_perspective_to_layers` aplicando homografia projetiva diretamente nos vértices e tangentes das camadas vetoriais
- [x] **Gradient tool and Edit Gradient/Texture:** `VectorEditTools::edit_shape_gradient` e opção *Edit Gradient Inside Selected Shape* no `StateGradient` editando degradê com máscara `Onto`
- [x] **Bring to Front, Bring Forward, Send Backward, Send to Back:** `VectorEditTools::reorder_layers` + os 4 comandos no popover *Contour & Shape Tools*
- [x] **Line tool: Alt snaps end to nearest shape:** `Alt` ou *Snap to Contour* no `StateBLine` encaixa a extremidade na forma mais próxima via `ContourSnapper::find_nearest_contour_point`
- [x] **Line tool: Curved Line Mode:** Modo *Curved Line* (3 cliques) via `ShapeBuilder::build_curved_line` no `StateBLine`
- [x] **Line tool: S Curve Line Mode:** Modo *S Curve Line* (4 cliques) via `ShapeBuilder::build_s_curve_line` no `StateBLine`
- [x] **Ellipse tool:** Modo *Ellipse Mode (Independent X/Y Radii)* no `StateCircle` gerando elipse Bezier cúbica real (`ShapeBuilder::build_ellipse`)
- [x] **Polyline: Alt moves only the outer handle, Shift locks handle to 15 degrees:** Modificadores `Alt` (`move_outer_handle_only`) e `Shift` (`quantize_handle_15deg`) no `StateBLine`
- [x] **Smooth Selected Strokes:** `VectorEditTools::smooth_selected_strokes` suavizando vários traços selecionados em um único passo com Undo
- [x] **Flip Horizontal/Vertical e Rotate 90 CW, 90 CCW, 180:** `VectorEditTools::step_transform_layers` + botões *Rotate 90° CW*, *Rotate 90° CCW* e *Rotate 180°* no `StateNormal`
- [x] **Contour Editor properties (Snap to Contour, Snap and Align, Snap to Grid, Tip Style):** `ContourSnapper::snap_and_align` + controles *Snap to Contour* e *Tip Style* no `StateNormal`
- [x] **Pencil Properties (Start, End e Join style, Draw Circle):** `ShapeBuilder::apply_cap_and_join` (`Round`, `Flat`, `Peak`, `Squared` + `Round`, `Bevel`, `Miter`) e `Shift` para círculo perfeito no `StateCircle`
- [x] **Line tool properties (largura, presets, Snap to Contour, Auto-Close Gap, Auto-Flatten):** Opções *Snap to Contour*, *Auto-Close Gap*, *Auto-Flatten* e *Join Style* no `StateBLine`
- [x] **Line Building Mode:** Modo *Line Building Mode* no `StateBLine` unindo segmentos conectados automaticamente
- [x] **Straight Line, Curve Line e S Curve Line modes:** Seletor *Line Mode* com *Polyline*, *Straight Line*, *Curved Line* e *S Curve Line* no `StateBLine`
- [x] **Polyline properties (Snap to Contour, Trim Extra Lines, presets de lápis):** Encaixe no contorno, estilo de junção e integração com `ShapeBuilder` no `StateBLine`
- [x] **Text Selection (Font, Bold, Italic, alinhamento, Kerning, Indent, Line Spacing):** `VectorEditTools::apply_text_style_to_layers` e botão *Apply to Selected Text* no `StateText`
- [x] **Text tool properties (Font, Bold, Italic, alinhamento, Kerning, Auto Kern, Indent, Line Spacing):** Novos parâmetros `kerning` e `indent` no `Layer_Freetype` + controles completos de tipografia no `StateText`

## 18. T8.5 · Cor e paletas (43)

- [x] **Palette Operations dialog (Clone, Rename, Delete):** Popover GTK 4-compatível *Palette Ops* em `Dock_PalEdit` + `PaletteManager` com Clone, Duplicate, Rename e Remove/Delete por nível
- [x] **Create Palette from Selection:** `PaletteManager::create_palette_from_selection` e botão no `Dock_PalEdit` gerando paleta com novos Colour IDs a partir das camadas selecionadas
- [x] **Colour Picker with wheel and HSV/RGB fields:** Aba *Wheel & Tint* em `Widget_ColorEdit` com roda HSV interativa em Cairo + campos H, S, V, R, G, B e Alfa
- [x] **Colour Storage Library:** `PaletteManager::add_to_storage_library` / `list_storage_library` guardando amostras reutilizáveis fora da paleta de cena
- [x] **Delete colour swatch:** `PaletteManager::delete_swatch` retornando contagem de zonas órfãs (`count_color_id_references`) e bloqueando amostras protegidas
- [x] **Gradient colour swatch (linear, radial):** `HarmonySwatch` com `SWATCH_LINEAR_GRADIENT` e `SWATCH_RADIAL_GRADIENT` aplicados diretamente em formas e linhas
- [x] **Colour display mode (list / swatch, show RGB values):** `SwatchDisplayMode` (*Swatch View*, *List View*, *RGB Values*) no `Dock_PalEdit`
- [x] **Copy and Paste colours (as new, as clone, values):** `copy_swatch`, `paste_swatch_as_new`, `paste_swatch_as_clone` e `paste_swatch_values` em `PaletteManager`
- [x] **Colour space management:** `ColourSpaceManager` com conversão matricial entre `sRGB`, `Linear Rec.709`, `Rec.2020`, `ACEScg` e `Display P3`
- [x] **Working colour space for the scene:** Seleção do espaço de cor de trabalho persistida nos metadados da cena (`lullaby:color_space`, `lullaby:bit_depth`)
- [x] **Palette location (Element, Scene, Job, Environment):** `PaletteLocation` suportando níveis `Element`, `Scene`, `Job` e `Environment`
- [x] **Colour IDs link drawings to swatches:** `HarmonySwatch::color_id` ligado a `ValueNode`s exportados (`lullaby_cid_<id>`) + recuperação de IDs órfãos (`recover_orphan_color_id`)
- [x] **Master palette per character:** Flag `is_master_palette` + trava `master_lock_enabled` e proteção por amostra (`protected_swatch`)
- [x] **Back up palettes:** `PaletteManager::backup_palettes_to_dir` salvando cópias `.lpal` preservando todos os Colour IDs
- [x] **Create palette (colour / pencil texture):** Criação dedicada de `PALETTE_COLOUR` e `PALETTE_PENCIL_TEXTURE` no `Dock_PalEdit`
- [x] **Link palette:** `PaletteManager::import_or_link_palette_file` mantendo vínculo com o arquivo de paleta na cena
- [x] **Link to External palette:** Modo `is_external_link=true` preservando caminho externo (`.lpal`, `.plt`, `.gpl`)
- [x] **Duplicate palette:** `PaletteManager::duplicate_palette` criando cópia independente com novos Colour IDs
- [x] **Rename palette:** `PaletteManager::rename_palette` + controle direto no popover *Palette Ops*
- [x] **Optimize Palettes (remove, delete, merge):** `PaletteManager::optimize_palettes` removendo paletas sem uso e mesclando paletas idênticas
- [x] **Optimize Colours (unused, duplicate):** `PaletteManager::optimize_colors` detectando/mesclando duplicatas (religando camadas ao ID mantido) e removendo amostras sem uso
- [x] **Link palette / Link to External / Import palette:** Suporte nativo a `.lpal`, Harmony `.plt` (preservando IDs hex) e GIMP `.gpl`
- [x] **Remove / Remove and Delete on Disk / Rename palette:** `PaletteManager::remove_palette(id, delete_on_disk)` apagando opcionalmente o arquivo no disco
- [x] **Duplicate palette / Clone palette:** Distinção real entre *Duplicate* (novos IDs) e *Clone* (mesmos Colour IDs para troca dia/noite)
- [x] **Display Colour Values / Swatch Mode:** Alternância entre *Swatch View*, *List View* e *RGB Values* no `Dock_PalEdit`
- [x] **Cut / Copy / Paste Colour Values / Paste As New / Paste As Clones / Copy Colour ID:** Conjunto completo de operações de área de transferência de amostras em `PaletteManager`
- [x] **Edit Gradient/Texture tool:** Amostras de gradiente/textura aplicadas com máscara `Onto` vinculada à forma pintada
- [x] **Edit texture or gradient on pencil line:** `PaletteManager::apply_swatch_to_pencil_line` aplicando textura em `lullaby_textured_outline` ou gradiente `Onto` na linha
- [x] **Colour palette (new, edit swatch):** `Dock_PalEdit` + `PaletteManager` criando e editando amostras com atualização imediata
- [x] **Colour Editor panel (H, S, V, R, G, B, alfa, Tint Mode Offset e Blend):** Aba *Wheel & Tint* em `Widget_ColorEdit` + `PaletteManager::tint_color` / `tint_palette` (*Offset* e *Blend*)
- [x] **Add Palette, Remove Palette, Order Palette List, Show Colour/Pencil Texture/All Palettes:** Barra superior do `Dock_PalEdit` com seletor, ordem (`↑`/`↓`), filtro (*All* / *Colour* / *Pencil Textures*) e adicionar/remover
- [x] **Set Current Brush / Pencil / Paint Colour e Link/Unlink Three Colours:** `ToolColorSwatches` integrado ao `Widget_Defaults` com três amostras independentes + botão *Link*
- [x] **Colour Swatch List (nome, adicionar, remover, Add Texture):** Lista completa de amostras com nome, sólido, gradiente linear/radial e textura
- [x] **Override colour (Override colour mode):** `PaletteManager::override_single_color` sobrescrevendo qualquer Colour ID individualmente na cena
- [x] **Whole Palette Overrides (clone palettes):** `PaletteManager::apply_palette_override` trocando um personagem inteiro de Dia para Noite pela paleta clonada sem repintar
- [x] **Add database / file system palette to override:** Importação direta de `.plt`/`.gpl`/`.lpal` do disco aplicada como override sobre os mesmos Colour IDs
- [x] **Fade to alternate palette:** `PaletteManager::fade_to_palette` interpolando a cena entre duas paletas clonadas com fator `0..1`
- [x] **Fade individual colours to custom colours:** `PaletteManager::fade_individual_color` interpolando um Colour ID específico para qualquer cor alvo
- [x] **Animate Colour Fade (Fade parameter):** `fade_to_palette` / `fade_individual_color` gravando keyframes animados nos `ValueNode_Animated` por tempo `t`
- [x] **Clone palette:** Comando *Clone Palette (Keep IDs)* no popover *Palette Ops* e `PaletteManager::clone_palette`
- [x] **Colour Management command set:** Proteção de amostra (`set_swatch_protected`), vinculação de IDs, override, fade e otimização no `PaletteManager`
- [x] **Scene Settings › Colour Space Management (espaço de trabalho, 16 ou 32 bits):** Seleção de `sRGB`, `Linear Rec.709`, `Rec.2020`, `ACEScg`, `Display P3` e `8/16/32 bits` no `Dock_PalEdit` e `ColourSpaceManager`
- [x] **Advanced Palette Lists:** Listas de paletas por elemento (`PALETTE_LOC_ELEMENT`, `list_element_palettes`) além de Scene, Job e Environment

## 19. T7.8 · Pintura avançada (10)

- [x] **Close Gaps dialog:** Popover *Close Gaps...* (GTK 4-safe) e `PaintBucket::close_gaps_auto` fechando frestas abertas da Line Art em lote com traços invisíveis
- [x] **Unpaint:** `MODE_UNPAINT` removendo a tinta da forma e preservando a zona (`keep_unpainted_zone`) ou removendo a camada com undo
- [x] **Paint tool:** `PaintBucket::fill_advanced` pintando áreas fechadas e linhas de lápis/contorno diretamente no clique (*Paint Pencil Lines*)
- [x] **Close Gap tool:** Modo *Close Gap* em dois cliques e `PaintBucket::close_gap_stroke` inserindo traço invisível (`CloseGapStroke`, `amount = 0`) na Color Art
- [x] **Repaint mode and Repaint tool:** Modo restrito `MODE_REPAINT` que só recolore zonas já pintadas (ignora áreas sem tinta)
- [x] **Unpaint mode:** Modo próprio *Unpaint* no seletor *Paint Mode* do `StateFill`, funcionando em desenhos vetoriais e camadas bitmap
- [x] **Recolour Drawings:** Popover *Recolour Drawings...* e `PaintBucket::recolour_drawings` trocando cor em lote nos desenhos selecionados ou na cena inteira com tolerância e opção de linhas
- [x] **Paint Mode (Paint, Paint Unpainted, Repaint, Unpaint):** Seletor completo no `StateFill` com todos os 4 modos + *Close Gap* persistidos nas preferências
- [x] **Bitmap Options (Source, Alpha Threshold, Colour Tolerance, Maximum Overlap, Smooth):** `PaintBucket::fill_bitmap_surface` + popover *Bitmap Options...* operando em `Layer_Bitmap` / `Layer_LullabyRasterAnim` com *Current Layer* / *All Visible*
- [x] **Create Colour Art from Line Art:** Botão dedicado e `PaintBucket::create_colour_art_from_line_art` gerando traços invisíveis (`InvisibleStroke`) na Color Art que vedam preenchimentos mesmo com Line Art desativada

## 20. T7.4 · Mesa de luz e camadas de arte (6)

- [x] **Art Layer Manager:** Popover *Art Layers...* (GTK 4-safe) em `Widget_Defaults` + `ArtLayers::{clone_art_layer, merge_art_layers, clear_art_layer, set_art_layer_enabled, get_stats}` com opção *Apply to All Exposures* e undo completo
- [x] **Onion Skin and Light Table Transparency dialog:** Seção integrada de transparência da *Light Table* (`other_layers_opacity`, `art_layer_opacity`) ao lado dos controles de Onion Skin no popover do `CanvasView`
- [x] **Switch to Colour Art and Preview All Art Layers:** `ArtLayers::switch_to(COLOR_ART)` + seletor *Preview All Art Layers* / *Isolate Active Art Layer* com atualização imediata do `WorkArea` via `ScopedPreviewGuard`
- [x] **Break down character by tracing (Light Table):** Modo *Character Breakdown Trace Mode* + *Light Table* esmaecendo desenhos de referência não selecionados no `WorkArea` sem alterar o `.sif` nem o render final
- [x] **Switch to Colour Art / Preview Line Art and Colour Art:** Modos `PREVIEW_ACTIVE_ONLY` (só Colour Art ou Line Art), `PREVIEW_LINE_AND_COLOR` (Line + Colour Art ocultando Overlay/Underlay) e `PREVIEW_ACTIVE_WITH_LIGHT_TABLE`
- [x] **Light table:** `ArtLayers::LightTableConfig` + `ArtLayers::ScopedPreviewGuard` no `Renderer_Canvas` esmaecendo automaticamente camadas irmãs fora da camada/desenho selecionado no preview do canvas

## 21. T8.8 · Vista, onion skin e Shift & Trace (38)

- [x] **Rotate View:** `ViewTransformState` + rotação ao vivo no `Renderer_Canvas` com passos fixos (`-15°` / `+15°`) e reset instantâneo
- [x] **Previous / Next Drawing e Previous / Next Layer:** `PlaybackController::{flip_drawing, step_layer}` + botões diretos no popover *View* do `CanvasView`
- [x] **Drawing view (área de desenho, coordenadas do cursor, Colour Picker):** `WorkspaceViewMode::VIEW_DRAWING` com `cursor_world`, `cursor_color` e conversão de coordenadas em fields
- [x] **Preview Selected Drawings from Xsheet:** `PlaybackController::compute_selected_drawings_range` delimitando o intervalo de preview apenas para os desenhos selecionados
- [x] **Onion Skin button in Tools toolbar:** `AdvancedOnionState::selected_layers_only` + controles rápidos de onion skin integrados à barra do `CanvasView`
- [x] **Advanced Onion Skin:** `AdvancedOnionState::{include_frame, exclude_frame, resolve_frames}` permitindo escolher ou excluir desenhos um a um além dos quadros vizinhos
- [x] **Onion Skin view:** Popover completo de Onion Skin, Light Table e Shift & Trace no `CanvasView`
- [x] **Onion Skin handles in Timeline:** `AdvancedOnionState::{timeline_handle_past, timeline_handle_future, set_timeline_handles}` sincronizado com o `WorkArea`
- [x] **Disable and Enable Shift and Trace:** `ShiftTraceTable::set_enabled(false/true)` preserva todos os offsets, ângulos e escalas ao desativar/reativar
- [x] **Shift and Trace keyboard shortcuts:** `ShiftTraceProperties::{set_shortcut, get_shortcut, match_shortcut}` personalizáveis para `[` `]` `R` `Esc` no `Renderer_ShiftTrace`
- [x] **Select reference drawing with Ctrl click:** `Ctrl+Click` no `Renderer_ShiftTrace` usando `ShiftTraceProperties::pick_reference_frame_at` para selecionar o desenho de referência no canvas
- [x] **Shift previous or next drawing by clicking its onion skin:** Seleção direta do quadro de onion skin mais próximo no canvas para mover/girar imediatamente
- [x] **Mini Playback:** `PlaybackController::{mini_playback_before, mini_playback_after, compute_mini_playback_range}` + botão *Mini Playback* no `CanvasView` configurando play bounds e iniciando reprodução
- [x] **Preview Selected Drawings (Play window):** `compute_selected_drawings_range` + *Render & Play* acionando a janela de Preview sobre o intervalo escolhido
- [x] **Onion Skin quick count commands (0, 1, 2, 3):** Botões rápidos `0`, `1`, `2`, `3` no popover *View* + `AdvancedOnionState::set_quick_count`
- [x] **Import References / Use Current Drawing as Reference / Load Default References / Unload / Delete:** `ReferenceManager` completo com camadas marcadas `exclude_from_rendering(true)` e undo
- [x] **Shift and Trace tool properties (Enable, Cross Hair, manipuladores, contorno, Show/Hide Pegs, Peg Position):** `ShiftTraceProperties` + desenho de mira, manipuladores, escala por quadro e barra de pinos Acme (Topo/Base) no `Renderer_ShiftTrace`
- [x] **Render and Play:** Botão direto *Render & Play* no popover *View* do `CanvasView` acionando `on_preview_option()`
- [x] **Field Chart (grid with field units):** `GridOverlayConfig::build_field_chart_lines` (12 e 16 campos com diagonais e mira central) desenhado no `Renderer_Grid`
- [x] **Camera frame field chart units (fields):** `ViewTransformState::{world_to_fields, format_field_coords}` convertendo coordenadas de câmera para formato padrão `E/W, N/S`
- [x] **OpenGL View (modo rápido):** `ViewportRenderMode::RENDER_OPENGL_FAST` no seletor *Render Mode* do `CanvasView`
- [x] **Matte View:** `ViewportRenderMode::RENDER_MATTE` + filtro `apply_matte_view_argb32` no `Renderer_Canvas` exibindo silhueta alfa branco-no-preto em tempo real
- [x] **Render Current Frame / Auto Render:** `ViewControls::{auto_render, set_auto_render, request_render_current_frame}` + controles *Auto Render* e *Render Frame* integrados ao `Renderer_Canvas`
- [x] **Quick Close-up:** `ViewTransformState::toggle_quick_closeup` + botão *Close-up* alternando entre zoom atual e aproximação rápida
- [x] **Preview Cancel, Jog and Shuttle:** `PlaybackController::{jog_step, set_shuttle, cancel_preview}` no motor de reprodução
- [x] **Safe area:** `GridOverlayConfig::build_safe_area_rects` (90% Action Safe + 80% Title Safe) desenhado com tracejado no `Renderer_Grid`
- [x] **Flipping (flip through drawings):** `PlaybackController::flip_drawing` + comandos *Prev Drawing* / *Next Drawing* no `CanvasView`
- [x] **Rotoscoping:** `ReferenceManager::setup_rotoscoping_layer` criando camada de vídeo/sequência esmaecida na base da pilha e excluída do render final
- [x] **Toggle Full Screen:** `ViewTransformState::cycle_fullscreen` alternando entre `FULLSCREEN_OFF`, `FULLSCREEN_CANVAS` e `FULLSCREEN_HIDE_DOCKS`
- [x] **Rotate View CW / CCW / Reset Rotation:** Comandos *Rot -15°*, *Rot +15°* e *Reset Rot* no popover *View* + `Renderer_Canvas`
- [x] **Show Strokes / Show Strokes with Colour Wash:** `RENDER_STROKES` e `RENDER_STROKES_COLOUR_WASH` + filtro `apply_strokes_view_argb32` destacando contornos em azul ciano com lavagem opcional de 35%
- [x] **Show Grid, Grid Outline Only, Underlay, Overlay:** `GridOverlayConfig::{outline_only, placement}` com suporte a contorno apenas e posicionamento *Underlay* / *Overlay*
- [x] **Square Grid / 12 Field Grid / 16 Field Grid:** Seletor *Grid / Field Chart* no `CanvasView` + `Renderer_Grid`
- [x] **Default zoom settings (Camera, Top, Side):** `ViewTransformState::{default_zoom_camera, default_zoom_top, default_zoom_side, default_zoom_for}`
- [x] **Proportion Grid divisions:** `GridOverlayConfig::build_proportion_grid_lines` + spin `2..16` no `CanvasView` e desenho no `Renderer_Grid`
- [x] **Quick Close Up Zoom Factor and Maximum Zoom:** `ViewTransformState::{quick_closeup_factor, max_zoom, clamp_zoom}`
- [x] **Shortcut Zooms on Mouse:** `ViewTransformState::shortcut_zooms_on_mouse` configurável
- [x] **Touch Interface gestures (pan, zoom, rotate):** `ViewTransformState::{touch_pan_enabled, touch_zoom_enabled, touch_rotate_enabled, apply_touch_rotate}`

## 22. T7.5 · Guias de desenho (13)

- [x] **Ruler guide:** `GUIDE_RULER` posicionável e rotacionável prendendo traços livres no ângulo da régua via `DrawingGuides::constrain_stroke` no `StateDraw`
- [x] **Square Grid guide:** `GUIDE_SQUARE_GRID` rotacionável com desenho no `Renderer_Guides` e trava automática no eixo ortogonal mais próximo
- [x] **Enable and disable guides (Shift+G):** Atalho `Shift+G` no `CanvasView` + opção *Enable Guides* ativando/desativando renderização e restrição de traços
- [x] **Rename, reorder and delete guides:** `rename_guide`, `move_guide_up`, `move_guide_down`, `reorder_guide` e `delete_guide` no `DrawingGuides` e no popover *Guides*
- [x] **Guides saved in the scene and undoable:** Persistência em metadados da cena (`lullaby_drawing_guides`) via `CanvasInterface::set_meta_data` (`CanvasMetadataSet`) com Undo/Redo completo
- [x] **Symmetry mirroring while editing points:** `DrawingGuides::mirror_point_edit` espelhando vértice e tangentes no ponto simétrico correspondente durante edição
- [x] **Drawing Guides list (Guides view):** Popover *Guides* (GTK 4-safe) na barra do `CanvasView` com lista ordenada, ângulo, renomeação, reordenação e remoção
- [x] **Symmetry Guides (Vertical, Horizontal, Dual Axis):** `GUIDE_SYMMETRY_VERTICAL`, `GUIDE_SYMMETRY_HORIZONTAL` e `GUIDE_SYMMETRY_DUAL` com espelhamento de 1 ou 3 cópias (4 quadrantes)
- [x] **Align with Guide, Lock Guides, Enable Guide:** Controles independentes travando edição/remoção quando *Lock Guides* está ativo e alinhando traços quando *Align with Guide* está ativo
- [x] **Guides view (Enable Guide, Align with Guide, Lock Guide, Show Reference Lines, Full Cursor Display):** Todas as 5 opções de visualização integradas ao popover *Guides* e renderizadas ao vivo no `Renderer_Guides`
- [x] **New Symmetry Guide (Vertical, Horizontal, Dual Axis):** Comandos dedicados no popover *Guides* + criação automática de traços espelhados ao vivo no `StateDraw`
- [x] **Alignment Guides toolbar (New Horizontal, New Vertical):** Botões `+ H-Align` e `+ V-Align` criando guias de alinhamento horizontal/vertical
- [x] **Clear Alignment Guides:** Comando *Clear Align* (`DrawingGuides::clear_alignment_guides`) removendo todas as guias de alinhamento destravadas com Undo

## 23. T7.7 · Morphing entre desenhos (7)

- [x] **Morphing tool:** `MorphingEngine::{resample_contour, align_contours}` com correspondência automática por comprimento de arco, alinhamento cíclico de menor distância e pontos de dica (`MorphHint`) entre formas de qualquer quantidade de vértices
- [x] **Create Morphing:** `MorphingEngine::create_morphing` + popover *Morph* gerando sequência de morphing vetorial nativa em `Layer_Switch` (100% compatível com `.sif`) entre quaisquer duas camadas vetoriais
- [x] **Morphing layers:** `MorphingEngine::{create_morph_layer, list_morph_layers}` criando grupos `MorphLayer:` independentes para sequências paralelas no mesmo desenho
- [x] **Morphing velocity function curve:** `MorphVelocityCurve` (Bézier cúbica com *Linear*, *Ease In*, *Ease Out*, *Ease In-Out* e curva personalizada) + `update_velocity_curve` controlando o progresso de toda a sequência
- [x] **Insert Morphing Key Drawing:** `MorphingEngine::insert_morphing_key_drawing` congelando o quadro intermediário em um desenho vetorial editável e dividindo a sequência em duas metades ligadas
- [x] **Delete Morphing:** `MorphingEngine::delete_morphing` removendo a sequência de morphing da cena com Undo completo
- [x] **Morphing transparency (invisible colour holes, Flatten):** `MorphingEngine::{add_hole, flatten_with_holes}` interpolando furos transparentes simultaneamente com o contorno externo e achatando via `PaintBucket::join_loops`

## 24. T3.2 · Câmera no core (19)

- [x] **Camera layer / Add Camera:** Camada nativa `Layer_LullabyCamera` (`lullaby_camera`) em `mod_lullaby_nodes` + `CameraManager::add_camera` e botão `+ Camera` no `CanvasView`
- [x] **Camera as a peg child (animate the camera through a peg):** Parâmetros `peg_position`, `peg_z_pos`, `peg_angle`, `peg_scale` compostos sobre a pose local da câmera + `CameraManager::set_camera_peg_pose`
- [x] **Position camera frame with tools:** `Layer_LullabyCamera::get_transform` / `hit_check` e `CameraManager::set_camera_pose` movendo, girando e escalando o enquadramento
- [x] **Camera properties (numeric position, angle, zoom):** Parâmetros nativos animáveis (`position`, `z_pos`, `angle`, `zoom`, `fov_deg`) no Params e no popover *Camera*
- [x] **Camera truck in / truck out (Z move):** Parâmetro `z_pos` e `CameraManager::truck_camera` com paralaxe 3D multiplano real em pixels renderizados
- [x] **Camera type (Perspective, Orthographic):** Enum `camera_type` (`0 = Perspective` com paralaxe por `z_depth`, `1 = Orthographic` sem paralaxe) no `Layer_LullabyCamera`
- [x] **Render View for camera line thickness preview:** Parâmetro `line_thickness_preview` + `CameraManager::set_line_thickness_preview` e opção no popover *Camera*
- [x] **Set up a multiplane in Top and Side views:** `CameraManager::compute_multiplane_layout` projetando todas as camadas e o frustum da câmera em *Top View* `(X, Z)` e *Side View* `(Y, Z)`
- [x] **Add Camera:** `CameraManager::add_camera` inserindo `lullaby_camera` no topo da cena com Undo
- [x] **Parent Peg of camera:** `+ Camera & Peg` criando câmera com composição de Peg pai (`Camera-P`) e `set_camera_peg_pose`
- [x] **Position camera with Transform / Rotate / Scale:** Composição completa de posição XY, rotação `angle`, escala `zoom` e Peg pai
- [x] **Animate camera:** `CameraManager::animate_camera_key` gravando waypoints `ValueNode_Animated` para `position`, `z_pos`, `angle`, `zoom` e `fov_deg`
- [x] **Maintain Size tool:** `CameraManager::{maintain_size_factor, apply_maintain_size}` ajustando `z_depth` e escala para preservar o tamanho aparente exato na câmera
- [x] **Layer type: Camera layer:** Camada nativa `lullaby_camera` registrada no inventário de `mod_lullaby_nodes`
- [x] **Camera:** Motor de câmera nativa no core Cobra (`TaskTransformationAffine` + `TaskBlend` multiplano por `z_depth`)
- [x] **Camera:** Renderização nativa multiplano em perspectiva e ortográfica operando em CPU e WebGPU
- [x] **Camera › Override Scene FOV / FOV animável:** Parâmetros `override_scene_fov` e `fov_deg` animáveis por waypoints alterando a distância focal em tempo real
- [x] **Render from a chosen camera:** Suporte a múltiplas câmeras (`active_camera`, `set_active_camera`) e `CameraManager::render_from_camera` renderizando de qualquer câmera escolhida sem alterar o estado da cena
- [x] **Orthographic camera:** Modo ortográfico nativo (`camera_type = 1`) removendo paralaxe de profundidade com zoom e rotação uniformes

## 25. T8.11 · Partículas em nós (28)

- [x] **Particle system structure (Region, Action, Baker, Visualizer):** Grafo modular `ParticleSystemGraph` em `synfigapp/particlesystem.{h,cpp}` estruturado em `RegionCompositeNode` → `System Composite` (Action Nodes) → `ParticleBakerNode` → `ParticleVisualizerNode` sincronizado com camada `lullaby_particles`
- [x] **Region / Region Composite nodes:** `PlanarRegionNode` e `RegionCompositeNode` com operações booleanas `REGION_UNION`, `REGION_INTERSECT` e `REGION_SUBTRACT`
- [x] **Action nodes (Sprite Emitter, Velocity, Move-Particles):** Nós de ação dedicados `SpriteEmitterNode`, `VelocityNode`, `GravityNode`, `WindFrictionNode`, `KillNode`, `MoveParticlesNode`, `SizeNode`, `RotationVelocityNode` e `RandomNode`
- [x] **Particle-Baker:** `ParticleBakerNode` com simulação passo a passo determinística por quadro, `max_particles`, `prewarm_frames`, `seed` e cache por quadro (`bake_to_frame` / `clear_cache`)
- [x] **Particle-Visualizer:** `ParticleVisualizerNode` com ordenação de partículas, renderização de sprites/discos/pontos (`render_frame`) e suporte a escala de Peg pai
- [x] **Size:** `SizeNode` com curva de tamanho por idade normalizada (`size_start`, `size_mid`, `size_end`) avaliada continuamente em `SizeNode::evaluate`
- [x] **Baker:** Simulação iterativa por passos (`ParticleSystemGraph::step_one_frame`) com estado persistente e cache determinístico quadro a quadro
- [x] **Baker › Age Particles / Move Position / Move Angle:** Interruptores independentes `age_particles`, `move_position` e `move_angle` no `ParticleBakerNode` e no popover **Partículas**
- [x] **Gravity:** `GravityNode` com aceleração 3D (`accel_xy`, `accel_z`) atuando por passo de simulação
- [x] **Kill:** `KillNode` com filtros independentes `kill_younger_than`, `kill_older_than` e eliminação por região (`use_kill_region` + `PlanarRegionNode`)
- [x] **Move Particles:** `MoveParticlesNode` com `follow_previous` (partículas seguindo a partícula anterior em enxame/trilha) e `orbit_enabled` em torno de `orbit_center`
- [x] **Planar Region:** `PlanarRegionNode` suportando cinco formas geométricas: `REGION_RECTANGLE`, `REGION_CIRCLE`, `REGION_LINE`, `REGION_POINT` e `REGION_POLYGON` (point-in-polygon + amostragem)
- [x] **Random:** `RandomNode` aplicando jitter controlado em posição (`pos_jitter`), velocidade (`vel_jitter`), tamanho (`size_jitter`) e rotação (`rot_jitter_deg`)
- [x] **Rotation Velocity:** `RotationVelocityNode` com velocidade angular 3D nos eixos X, Y e Z (`rot_x_deg`, `rot_y_deg`, `rot_z_deg`) e aleatoriedade de eixo (`axis_randomness`)
- [x] **Sprite Emitter:** `SpriteEmitterNode` emitindo partículas com suporte a superfície de sprite (`sprite_surface`) e modulação de cor/alfa no `ParticleVisualizerNode`
- [x] **Sprite Emitter › Number of Particles e Probability of Generating Any Particles:** Controle de `number_of_particles` por quadro e probabilidade `probability_of_generating` (0..1)
- [x] **Sprite Emitter › Age at Birth, Maximum Lifespan e Sigma:** `age_at_birth`, `max_lifespan` e desvio padrão gaussiano `lifespan_sigma` (Box-Muller determinístico)
- [x] **Sprite Emitter › Minimum e Maximum Initial Rotation:** Faixa `min_initial_rotation_deg` .. `max_initial_rotation_deg` sorteada na emissão
- [x] **Sprite Emitter › Particles Mass / Align Initial Velocity:** `particle_mass` escalando forças externas e `align_initial_velocity` orientando o ângulo inicial ao vetor velocidade
- [x] **Sprite Emitter › Directional Scale, Align with Direction, Flip X/Y, Keep Volume:** Alongamento `directional_scale` ao longo da velocidade, `align_with_direction`, inversões `flip_x`/`flip_y` e preservação de área `keep_volume` (`scale_x * scale_y == 1`)
- [x] **Sprite Emitter › Colouring Strategy (cor do desenho, por idade, por quadro):** `ColouringStrategy` (`COLOUR_DRAWING`, `COLOUR_BY_AGE` com gradiente `age_color_start`→`age_color_end`, `COLOUR_BY_FRAME`)
- [x] **Sprite Emitter › Blend Mode e Blend Intensity:** `ParticleBlendMode` (`PBLEND_NORMAL`, `PBLEND_ADD`, `PBLEND_MULTIPLY`, `PBLEND_SCREEN`) e fator `blend_intensity` no compositor de partículas
- [x] **System Composite:** Composição ordenada de todos os nós de ação dentro de `ParticleSystemGraph` ligada ao Baker e sincronizada com `lullaby_particles`
- [x] **Velocity:** `VelocityNode` com modos `VEL_CONSTANT`, `VEL_CONICAL`, `VEL_SLICE`, `VEL_BILATERAL` e `VEL_INTERPOLATED` + `spread_deg`, `speed_min` e `speed_max`
- [x] **Visualizer:** `ParticleVisualizerNode` com ordenação selecionável `ParticleSortOrder` (`PSORT_NONE`, `PSORT_AGE_ASC`, `PSORT_AGE_DESC`, `PSORT_TYPE`, `PSORT_DEPTH`)
- [x] **Visualizer › Fix Output Alpha / Scale Using Parent Peg / Global Scaling Factor:** Opções `fix_output_alpha` (clamping de alfa ≤ 1.0), `scale_using_parent_peg` e `global_scaling_factor`
- [x] **Wind-Friction:** `WindFrictionNode` com vetor `wind_xy`, arrasto `friction_drag` e restrição de velocidade `min_speed`/`max_speed`
- [x] **Particle command set:** `ParticleSystemManager` com predefinições (`Basic`, `Rain`, `Snow`, `Swarm`, `Confetti`), **Dots Mode** (`dots_mode` / `toggle_dots_mode_all`), limpeza de cache e popover **Partículas** na barra superior

## 26. T8.10 · Som e lip-sync (13)

- [x] **Enable Sound / Enable Sound Scrubbing:** `SoundManager::{set_sound_enabled, set_sound_scrubbing_enabled, scrub_frame}` com extração de fatia PCM, RMS, pico e boca ativa por quadro + controles no popover **Som**
- [x] **Sound Display (Sound Name, Mouth Shapes, Waveform):** Bandeiras combináveis `SoundDisplayFlags` (`SOUND_DISPLAY_NAME`, `SOUND_DISPLAY_MOUTH_SHAPES`, `SOUND_DISPLAY_WAVEFORM`) com seleção direta no popover **Som**
- [x] **Sound Edit:** Edição completa de `SoundClip` (início, fim, offset de fonte, sincronia, volume, mudo, divisão de clipe e envelope) sincronizada com a camada `sound`
- [x] **Sound Layer:** `SoundManager::import_sound_layer` criando camada nativa `sound` com ação desfazível (Undo/Redo), metadados de áudio e sincronização de parâmetros
- [x] **Sound Element editor:** Editor de elemento de áudio com corte de início/fim, divisão de clipe (`split_clip`), fade in/out, pontos de envelope e prévia de forma de onda no popover **Som**
- [x] **Crop Sound (start and end frame):** `SoundManager::crop_sound` ajustando `start_frame`, `end_frame`, `source_offset_frames`, `delay` e waypoints animados de `volume` para silenciar fora da faixa recortada
- [x] **Show Sound Waveforms in Timeline:** Opção `show_waveforms_in_timeline` + `SoundManager::compute_timeline_waveform` calculando picos mín/máx e RMS por quadro para exibição inline na timeline
- [x] **Lip-sync preview and manual phoneme change:** Detecção automática dos 8 fonemas Preston Blair/Harmony (`X/A/B/C/D/E/F/G`) em `auto_detect_lipsync`, prévia por quadro (`preview_mouth_at_frame`), troca manual (`set_phoneme_at_frame`) e aplicação com waypoints constantes em camada `switch` (`apply_lipsync_to_switch_layer`)
- [x] **Synchronize to audio track:** `SoundManager::synchronize_to_audio_track` alinhando um ponto de referência de áudio a qualquer quadro da timeline, atualizando `delay` e deslocando o mapa de lip-sync automaticamente
- [x] **Import sound formats (.wav, .aiff, .mp3):** Leitores nativos multiplataforma em `SoundManager::inspect_audio_file` para `.wav` (PCM 8/16/24/32-bit e IEEE float), `.aiff`/`.aifc` (big-endian PCM + taxa IEEE-80) e `.mp3` (ID3v2 + quadros MPEG-1/2/2.5)
- [x] **Fade in and fade out envelope:** `SoundManager::{apply_fade_in_out, add_envelope_point, evaluate_volume_at_frame}` gerando curva linear por partes sincronizada via `ValueNode_Animated` no parâmetro `volume` da camada `sound`
- [x] **Enable Sound in playback:** Interruptor dedicado `playback_sound_enabled` (`set_playback_sound_enabled` / `is_playback_sound_enabled`) acessível diretamente no popover **Som**
- [x] **Audio bin detailed view:** `SoundManager::get_audio_bin` retornando `AudioBinEntry` detalhado (nome, formato, taxa de amostragem, canais, bits, duração, faixa início/fim, fades, volume, contagem de fonemas e camada vinculada) para todos os clipes e camadas `sound` da cena

## 27. T8.9 · Biblioteca, símbolos e skins (26)

- [x] **Skinning view:** `LibraryManager::{define_skin, apply_global_skin, apply_group_skin}` alternando skins globais e por grupo em todas as camadas `switch` da cena com Undo/Redo e campo dedicado no popover **Biblioteca**
- [x] **Library view with templates:** `LibraryCatalog` e `LibraryManager::{open_library, refresh_library, generate_all_thumbnails}` listando templates `.sif`/`.sifz`/`.sfg`/`.tpl` com miniaturas renderizadas
- [x] **Symbol:** `SymbolDef` apoiado em sub-canvas exportado nativo (`Canvas::new_child_canvas`) com pilha de navegação entrar/sair (`EditingStackEntry`)
- [x] **Linked symbol instances:** `LibraryManager::instantiate_symbol` criando camadas `group` vinculadas ao mesmo sub-canvas mestre — edições no símbolo refletem em todas as instâncias
- [x] **Create library folder:** `LibraryManager::create_library_folder` criando subpastas reais no sistema de arquivos (multiplataforma POSIX/Win32) e atualizando o catálogo
- [x] **Convert symbol to template:** `LibraryManager::convert_symbol_to_template` salvando o canvas do símbolo em `.sif` independente via `synfig::save_canvas` e atualizando a biblioteca
- [x] **Create Empty Symbol:** `LibraryManager::create_empty_symbol` criando definição de símbolo vazia e instanciando na cena
- [x] **Create Symbol from Timeline or Node view:** `LibraryManager::create_symbol_from_layers` encapsulando camadas selecionadas em um símbolo reutilizável e substituindo por uma instância vinculada
- [x] **Duplicate Selected Symbol:** `LibraryManager::duplicate_selected_symbol` com modo vinculado (compartilhando o mesmo canvas) ou cópia independente (`independent_copy = true`)
- [x] **Edit Symbol (enter and leave):** `LibraryManager::{enter_symbol, leave_symbol, leave_to_root}` com trilha de navegação (`editing_breadcrumb()`, ex.: `Top > HeroRig`)
- [x] **Expand Symbol (and in a Group):** `LibraryManager::expand_symbol` desempacotando camadas direto no canvas pai ou dentro de um `group` independente (`wrap_in_group = true`)
- [x] **Import files through Library (sound, images):** `LibraryManager::import_file_through_library` importando templates `.sif`, áudios (`.wav`/`.aiff`/`.mp3`) e imagens (`.png`/`.jpg`/`.svg`/etc.) direto da biblioteca
- [x] **Open Library:** `LibraryManager::open_library` suportando múltiplos catálogos simultâneos com modo leitura/escrita
- [x] **Refresh library:** `LibraryManager::{refresh_library, refresh_all_libraries}` reescaneando pastas de biblioteca sob demanda
- [x] **Create Symbol / Duplicate Selected Symbol / Expand Symbol:** Comandos unificados no `LibraryManager` e no popover **Biblioteca**
- [x] **List / Thumbnails / Details, Generate / Delete Thumbnails:** `LibraryViewMode` (`LIB_VIEW_LIST`, `LIB_VIEW_THUMBNAILS`, `LIB_VIEW_DETAILS`) e geração/remoção real de miniaturas `synfig::Surface` (`generate_thumbnail`, `delete_thumbnail`)
- [x] **New Symbol / Edit Symbol:** Fluxo integrado no popover **Biblioteca** e no conjunto de comandos `LibraryCommand`
- [x] **Import Files, Open Library, Close Library, New Folder, Remove Unused Files, Rename Template:** Conjunto completo `open_library`, `close_library`, `create_library_folder`, `rename_template`, `remove_unused_symbols` e `import_file_through_library`
- [x] **New / Rename / Remove Category, Remove Node:** Gerenciador de categorias da Node Library em `LibraryManager::{new_node_category, rename_node_category, remove_node_category, add_node_to_category, remove_node_from_category}`
- [x] **Library view (Preview Playback, Show drawing layers in separate view, pastas e busca):** `preview_playback_frame` renderizando quadros do template, `show_drawing_layers_separate`, subpastas e busca `search_items(query)`
- [x] **Editing Stack:** Pilha completa `editing_stack()` com profundidade `editing_depth()`, `current_editing_canvas()` e trilha exibida no popover **Biblioteca**
- [x] **Symbols for reused set pieces:** `instantiate_symbol` com `origin` e `z_depth` por instância compartilhando o mesmo sub-canvas para cenários repetidos
- [x] **Create Empty Symbol in Library:** `LibraryManager::create_empty_symbol_in_library` registrando símbolo vazio diretamente na biblioteca sem sujar o palco
- [x] **Library command set:** Enum `LibraryCommand` e despachante `LibraryManager::execute_command` cobrindo todas as ações de biblioteca e símbolos
- [x] **Template preferences (always create new drawings, palette behaviour):** `TemplatePreferences` (`always_create_new_drawings`, `TemplatePaletteMode`: Link/Copy/Reuse, `rename_conflicting_exports`) configurável no popover **Biblioteca**
- [x] **Library view:** Popover **Biblioteca** (GTK 4-safe) na barra superior integrando símbolos, pilha de edição, miniaturas, preferências de template e skins

## 28. T8.12 · Importar e vetorizar (30)

- [x] **Vectorize Line Art in Selected Drawing:** `ImportVectorizer::vectorize_surface_to_canvas` vetorizando desenhos com predefinições Preto e Branco / Cinza / Cor e opção `expand_to_under_art` enviando os traços para a camada de baixo
- [x] **Bitmap Resolution (pixel density) in Scene Settings:** `BitmapResolutionSettings` (`pixel_density_percent`, `effective_width()`, `effective_height()`) configurável no popover **Vetorizar**
- [x] **Transform bitmap artwork (resampled on next stroke):** `DeferredBitmapTransform` acumulando transformações não destrutivas e executando uma única reamostragem bilinear em `commit_resample_on_next_stroke`
- [x] **Layer type: Bitmap layer:** Suporte integrado a `import` e `lullaby_raster_anim` com escolha de destino (`IMPORT_AS_BITMAP_IMAGE`, `IMPORT_AS_TOONBOOM_BITMAP`, `IMPORT_AS_TOONBOOM_VECTOR`)
- [x] **Vectorization presets (Black and White, Grey, New/Edit Preset):** Predefinições nomeadas `Black and White`, `Grey`, `Color` + `add_or_update_preset` e `reset_default_presets`
- [x] **Distribute to Layers:** `ImportVectorizer::distribute_to_layers` desempacotando filhos de um grupo em camadas independentes com ação desfazível (Undo/Redo) e botão no popover
- [x] **Import as Toon Boom Bitmap Drawing:** `IMPORT_AS_TOONBOOM_BITMAP` criando camadas editáveis `lullaby_raster_anim` prontas para pintura com pincel
- [x] **Bitmap formats (JPEG, BMP, PNG 16-bit, TGA, PSD, TIFF, SGI, TVG, OMF, PAL, SCAN):** `ImportVectorizer::inspect_media_file` com leitores nativos C++11 para TGA, BMP, SGI, PSD, PNG 16-bit, JPEG, TIFF e detecção de TVG, OMF, PAL e SCAN (`supported_bitmap_formats()`)
- [x] **Import as Toon Boom Vector Drawing (vectorize):** `IMPORT_AS_TOONBOOM_VECTOR` vetorizando bitmaps automaticamente durante `import_images` em camadas `outline`
- [x] **Custom Vectorization Parameters:** Parâmetros completos em `VectorizePreset` (`threshold`, `close_gaps_px`, `remove_dirt_area`, `remove_holes_area`, `remove_hair_length`, `stroke_width_world`, `expand_to_under_art`)
- [x] **Import settings remembered:** `remembered_import_settings()` persistindo automaticamente os últimos ajustes usados em `import_images`
- [x] **Import multi-layer PSD (single layer):** Leitor nativo PSD (`8BPS`) inspecionando contagem/nomes das camadas (`is_multilayer`, `layer_names`) e decodificando o composto achatado com `flatten_psd_single_layer`
- [x] **Import QuickTime and video files:** `ImportVectorizer::import_movie` suportando `.mov`, `.mp4`, `.avi` e `.mkv`
- [x] **Vectorization style: Black and White:** Estilo padrão `"Black and White"` (`VEC_MODE_BLACK_AND_WHITE`) pronto de fábrica
- [x] **Vectorization Parameters dialog (preview, save .vof, load, defaults):** Prévia `VectorizeResult::preview`, `save_vof`, `load_vof`, `reset_default_presets` e controles no popover **Vetorizar**
- [x] **Vectorize imported items:** Vetorização integrada no pipeline de importação (`IMPORT_AS_TOONBOOM_VECTOR`) e sob demanda em qualquer superfície
- [x] **Import images: alignment (Vertical Fit, Horizontal Fit, Actual Size, Fit, Pan, Project Resolution):** `ImportVectorizer::compute_aligned_bounds` implementando matematicamente todas as 6 regras de alinhamento
- [x] **Create Symbol for imported items:** Opção `ImportSettings::create_symbol` encapsulando os itens importados em um Símbolo via `LibraryManager::create_symbol_from_layers`
- [x] **Import QuickTime movie (File > Import > Movie):** `import_movie` com faixa de quadros, taxa de fps e opções de sequência e áudio
- [x] **Import vector files dialog (AI, PDF, SVG):** `ImportVectorizer::import_vector_file` inspecionando e importando arquivos `.svg`, `.pdf` (`%PDF-`) e `.ai` com regra de alinhamento
- [x] **Timing columns linked to external files:** `ExternalTimingColumn` + `link_timing_column` e `resolve_external_file_at_frame` (com semântica de hold) vinculados a uma camada `switch`
- [x] **Movie (vídeo para sequência de imagens e áudio):** `MovieImportOptions::{extract_image_sequence, extract_audio_track}` gerando a sequência de quadros + camada `sound` sincronizada
- [x] **Create layer options (single, per filename, existing):** Enum `ImportLayerOption` (`IMPORT_SINGLE_LAYER`, `IMPORT_PER_FILENAME`, `IMPORT_INTO_EXISTING`) em `import_images`
- [x] **Alignment (Fit, Pan, Project Resolution, Vertical/Horizontal Fit, Actual Size):** Todos os 6 modos disponíveis em `ImportAlignmentRule` e no popover **Vetorizar**
- [x] **Pix2vec (vetorização em linha de comando):** `ImportVectorizer::{run_pix2vec, build_pix2vec_cli_command}` executando o pipeline e gerando comandos compatíveis `pix2vec`
- [x] **Pix2vec: threshold, gaps, remoção de sujeira, buracos e pelos:** Implementação completa de limiar, fechamento morfológico de lacunas (`close_gaps_px`), remoção de sujeira (`remove_dirt_area`), preenchimento de buracos internos (`remove_holes_area`) e poda de pelos 1px (`remove_hair_length`)
- [x] **utransform: converter bitmap e vetor (TGA, PSD, PNG, PDF etc.):** `ImportVectorizer::{run_utransform, write_surface_tga, write_surface_bmp}` com suporte a formatos TGA, BMP, PNG, PSD, PDF e PPM
- [x] **utransform: antialiasing, mostrar traços, alinhamento e crop:** `UTransformOptions` com `antialiasing` (bilinear vs nearest), `show_strokes`, `alignment` e `crop_enabled` + `crop_rect`
- [x] **Import preferences from file:** `ImportVectorizer::{export_preferences_to_file, import_preferences_from_file}` salvando e recarregando preferências de arquivo externo
- [x] **Alignment Rule for new element nodes:** `default_element_alignment()` configurável e aplicada como padrão para novos elementos importados

## 29. T8.13 · Exportar, render e jogos (31)

- [x] **Read and write EXR format:** `ExportManager::{write_exr, read_exr}` escrevendo e lendo OpenEXR 2.0 32-bit float RGBA nativamente com suporte a canais Cryptomatte (`CryptoObject00`)
- [x] **Write › Image Format TGA, TIF, PSD, SGI, DPX:** Escritores nativos C++11 multiplataforma em `ExportManager::{write_tga, write_tiff, write_psd, write_sgi, write_dpx}` selecionáveis no nó Write e no popover **Exportar**
- [x] **Write › Movie Options, Video Options e Sound Option:** `MovieExportOptions` unificando contêiner, codec, qualidade, limite de bitrate e opções de áudio (taxa de amostragem, canais, bitrate)
- [x] **Bitmap File Quality:** Parâmetro `bitmap_quality` (1..100) em `WriteNodeOptions` e `MovieExportOptions` + ajuste no popover **Exportar**
- [x] **Sprite sheet options (POT, Reuse Frames, Export Sprites Individually, clips por marcadores):** `ExportManager::export_sprite_sheet` com atlas potência de dois (`power_of_two`), deduplicação de quadros idênticos (`reuse_identical_frames` + `reuse_diff_threshold`), sprites individuais (`export_sprites_individually`) e clipes por marcadores (`clip_markers`)
- [x] **Batch rendering (send to render farm):** Fila de render em lote `ExportManager::{enqueue_batch_job, run_batch_queue, export_render_farm_manifest}` e botão **Enviar para Render em Lote** no popover **Exportar**
- [x] **Render debug log:** Registro estruturado `ExportManager::{debug_log, clear_debug_log, write_debug_log}` com contador ao vivo no popover **Exportar**
- [x] **QuickTime movie export (.mov):** Exportação `.mov` com gerador completo de argumentos FFmpeg em `ExportManager::build_ffmpeg_args`
- [x] **Movie codec settings (H.264, H.265, MPEG-4, Animation):** Enum `MovieCodec` com perfis dedicados `CODEC_H264` (`libx264`), `CODEC_H265` (`libx265`), `CODEC_MPEG4` (`mpeg4`) e `CODEC_ANIMATION_ALPHA` (`qtrle`)
- [x] **Apple ProRes 422 / HQ / LT / Proxy export:** Perfis nativos `CODEC_PRORES_422_PROXY` (0), `LT` (1), `422` (2) e `HQ` (3) via `prores_ks` (`yuv422p10le`)
- [x] **Apple ProRes 4444 / 4444 XQ with alpha:** Perfis nativos `CODEC_PRORES_4444_ALPHA` (4) e `CODEC_PRORES_4444_XQ_ALPHA` (5) com canal alfa 10-bit (`yuva444p10le`)
- [x] **Movie with transparency (Animation codec):** `CODEC_ANIMATION_ALPHA` (`qtrle` + `-pix_fmt argb`) preservando transparência total
- [x] **Movie audio options (sample rate, mono or stereo):** Parâmetros `audio_enabled`, `audio_sample_rate` (44100/48000 Hz), `audio_channels` (1 mono / 2 estéreo) e `audio_bitrate_kbps`
- [x] **Data rate limit:** Parâmetro `data_rate_kbps` gerando `-b:v <N>k -maxrate <N>k` + campo **Qualidade / kbps** no popover **Exportar**
- [x] **GIF dithering (none, diffusion, pattern):** `GifDitherMode` (`GIF_DITHER_NONE`, `GIF_DITHER_DIFFUSION` Floyd-Steinberg, `GIF_DITHER_PATTERN` Bayer 4x4) implementado em `ExportManager::quantize_for_gif` e nos filtros FFmpeg
- [x] **GIF loop option:** Parâmetro `gif_loop_count` (0 = infinito, N = repetições) propagado em `-loop`
- [x] **Image sequence export from the Write node:** `ExportManager::{format_sequence_filename, export_image_sequence}` com quadro inicial/final, prefixo e zeros à esquerda (`leading_zeros`) configuráveis
- [x] **Image formats (PNG, TIFF, JPEG, TGA, SGI, OpenEXR...):** Todos os 9 formatos cobertos em `ExportImageFormat` e `write_surface_format`
- [x] **16-bit and alpha image output (PNGDP4):** Escritor nativo `ExportManager::write_png_16bit` gravando PNG 16-bit RGBA válido com checksums CRC32/Adler32 (`EXP_IMG_PNGDP4_16BIT`)
- [x] **Export OpenGL frames:** `ExportManager::export_opengl_frames` renderizando quadros de prévia diretamente para pasta de saída
- [x] **Record and Play:** `ExportManager::record_and_play` gravando a sequência e retornando `PlaySession` pronta para reprodução
- [x] **Open in Player after export:** Opção `WriteNodeOptions::open_in_player_after_export` + interruptor no popover **Exportar**
- [x] **Render preview of Write node output in Play:** `PlaySession` construída a partir da saída do nó Write com comando de reprodução (`build_play_command`)
- [x] **Export to Easel JS:** Exportação automática `<base>_easeljs.json` com `images`, `framerate`, `frames` e mapa `animations` por clipe
- [x] **Metadata Editor (scene and node metadata):** `ExportManager::{set_scene_metadata, get_scene_metadata, set_node_metadata, get_node_metadata, export_metadata_json}` sincronizado com `canvas` e exportável em JSON para jogos
- [x] **Sprite resolutions (multiple target sizes):** `SpriteSheetOptions::resolution_scales` gerando atlas e metadados para múltiplas escalas em uma única passada
- [x] **Palette variations export:** `SpriteSheetOptions::palette_names` exportando variações de paleta automaticamente em lote
- [x] **Scene markers to export clips:** `SpriteSheetOptions::clip_markers` (`ExportClipMarker`) gerando intervalos nomeados na tabela `animations`
- [x] **Play application:** `ExportManager::build_play_command` e `PlaySession` integrando reprodução externa de sequências renderizadas
- [x] **Sprite Sheet (XML) palette variations from the Palettes tab:** Atributo `palette="..."` e arquivos XML individuais por variação de paleta
- [x] **Sprite Sheet (XML) Default export path:** `ExportManager::{set_default_sprite_export_path, default_sprite_export_path}` usado como destino padrão na exportação XML/JSON/PNG

## 30. T8.14 · Interface, preferências, atalhos e scripts (61)

- [x] **Scripts Manager dialog (botões de script na barra):** `WorkspacePrefsManager::{pin_script_to_toolbar, unpin_script_from_toolbar}` e `ScriptToolbarButton` com ícone, rótulo e dica na barra de scripts
- [x] **New / Import / Delete Script, Refresh Script File List:** `WorkspacePrefsManager::{new_script, import_script, delete_script, refresh_scripts}` gerenciando scripts em disco e memória
- [x] **Set External Editor, Set Target, Run, Debug, Stop:** `set_external_editor`, `set_target_function`, `run_script(id, debug_mode)` e `request_stop_script` integrados ao popover **Espaço de Trabalho**
- [x] **Extended Scripting Interface (drawings, tools, toolbars, Python):** `ExtendedScriptTool` e `register_extended_tool` permitindo registrar ferramentas, barras e callbacks customizados via Python
- [x] **Script Editor view:** `set_script_source`, `script_output()` e painel `"Script Editor"` registrado na lista de painéis disponíveis
- [x] **Create, delete and import scripts (user, scene, global locations):** Enum `ScriptLocation` (`SCRIPT_LOC_USER`, `SCRIPT_LOC_SCENE`, `SCRIPT_LOC_GLOBAL`) em `new_script` e `import_script`
- [x] **Scripting toolbar and Scripts Manager (buttons, icon, tooltip):** `ScriptToolbarButton` (`label`, `icon_name`, `tooltip`, `target_function`) e barra `"Scripting"` configurável
- [x] **Stop a running script (Esc):** `request_stop_script()` / `is_stop_requested()` interrompendo execuções de script + botão **Parar Script (Esc)**
- [x] **Run and Set Target:** Seleção de função alvo (`set_target_function`) e execução direcionada em `run_script`
- [x] **Running a command line utility:** `WorkspacePrefsManager::build_cli_utility_command` cobrindo utilitários CLI (`lullaby-render`, `pix2vec`, `utransform`, `lullaby-play`, `render_split.py`)
- [x] **Keyboard Shortcuts dialog (view, search, edit):** `WorkspacePrefsManager::{all_shortcuts, search_shortcuts, set_shortcut}` + caixa de busca instantânea no popover **Espaço de Trabalho**
- [x] **Camera command set:** Conjunto `CMDSET_CAMERA` pré-populado com atalhos Harmony (`Alt+O`, `Shift+G`, `Shift+M`, `Ctrl+Alt+S`)
- [x] **Deformation command set:** Conjunto `CMDSET_DEFORMATION` pré-populado (`Alt+R`, `Shift+D`)
- [x] **Drawing Mode command set:** Conjunto `CMDSET_DRAWING_MODE` pré-populado (`Alt+B`, `Alt+/`, `Alt+A`, `Z`)
- [x] **Exposure Sheet command set:** Conjunto `CMDSET_XSHEET` pré-populado (`K`, `B`, `Ctrl+M`)
- [x] **Function Editor command set:** Conjunto `CMDSET_FUNCTION_EDITOR` pré-populado (`Ctrl+E`, `Alt+F`)
- [x] **General command set:** Conjunto `CMDSET_GENERAL` pré-populado (`Ctrl+N`, `Ctrl+S`, `Ctrl+Z`, `Ctrl+Shift+V`, `Ctrl+Alt+V`)
- [x] **Shift and Trace command set:** Conjunto `CMDSET_SHIFT_TRACE` pré-populado (`Alt+T`, `Shift+R`)
- [x] **Timeline command set:** Conjunto `CMDSET_TIMELINE` pré-populado (`F6`, `F5`, `Shift+F`)
- [x] **Read Changed Drawings:** `WorkspacePrefsManager::read_changed_drawings` monitorando mtime de imagens externas e recarregando camadas modificadas + botão **Recarregar Alterados**
- [x] **Preferences dialog (Preference Set: Basic, Compositing, Cutout, Paperless, Rigging):** Enum `PreferenceSet` + `apply_preference_set` + `save_preferences_xml` / `load_preferences_xml` e seletor no popover
- [x] **Install on GNU/Linux (install script):** `WorkspacePrefsManager::build_installer_command(..., true)` gerando comandos padronizados `./install-lullaby.sh` além do AppImage
- [x] **Silent or non-interactive install (-quiet, -assumeyes, log output):** `InstallerOptions::{silent_quiet, assume_yes, log_file}` emitindo `-quiet`, `-assumeyes` e `-log`
- [x] **Installation components (application, desktop shortcuts, PATH, URL scheme):** Flags `comp_application`, `comp_desktop_shortcuts`, `comp_add_to_path` e `comp_url_scheme` em `InstallerOptions`
- [x] **Add binaries to PATH:** Opção `comp_add_to_path` (`+path`) no instalador
- [x] **Language choice in installer:** Opção `InstallerOptions::language` (`en_US`, `pt_BR`) emitindo `-lang=`
- [x] **Batch processing (vectorize and render queues):** Fila unificada `WorkspacePrefsManager::{enqueue_batch_process, batch_process_queue}` aceitando jobs `"vectorize"` e `"render"`
- [x] **Wacom tablet support:** `TabletPrefs` (`wacom_enabled`, `tilt_enabled`, `eraser_tip_enabled`, `pressure_gamma`)
- [x] **Back Up Scene:** `WorkspacePrefsManager::backup_scene` salvando cópia `.sif` nomeada na pasta de backup
- [x] **Remove Unused Files:** Integrado via `LibraryManager::remove_unused_symbols`, plugin `scene-cleanup` e `WorkspacePrefsManager::check_files`
- [x] **Online Help, Getting Started, Toon Boom on the Web:** `WelcomeScreenConfig::{online_help_url, getting_started_url, web_portal_url}`
- [x] **Scripting, Extended Scripting, Script Node e Python Interface Documentation:** `WelcomeScreenConfig::scripting_docs_url` apontando para a documentação Python/Plugins do Lullaby
- [x] **Toolbars (mostrar e esconder barras):** `WorkspacePrefsManager::{set_toolbar_visible, is_toolbar_visible}` controlando barras temáticas (`File`, `Edit`, `Playback`, `Scripting`, `Deformation`, `ArtLayers`)
- [x] **Painéis (Camera, Colour, Coord. and Control Points, Drawing, Function, Layer Properties, Library, Message Log, Reference View, Node Library, Node View, Timeline, Tool Properties, Xsheet, Metadata, Script Editor):** Todos os 16 painéis registrados em `available_panels()`, `set_panel_visible`/`is_panel_visible` e `message_log()`
- [x] **Report an Issue in the system browser:** `WelcomeScreenConfig::report_issue_url` apontando para `https://github.com/pattchvs/lullaby/issues/new`
- [x] **Full Scene Antialiasing (samples, Quality or Performance mode):** `PreviewRenderPrefs::{fsaa_samples, fsaa_quality_mode}` (0/2/4/8/16 amostras e modo Qualidade/Desempenho)
- [x] **Tablet support (Wintab):** Opção dedicada `TabletPrefs::wintab_enabled` para alternância Wintab/GTK no Windows
- [x] **Customize keyboard shortcut (Clear, Default, Replace, Duplicate):** Métodos dedicados `clear_shortcut`, `reset_shortcut_default`, `set_shortcut(..., replace_conflicts)` e `duplicate_shortcut`
- [x] **Preferences file location:** `WorkspacePrefsManager::resolve_preferences_file_path()` respeitando a variável de ambiente `LULLABY_PREFS_PATH` com fallback multiplataforma
- [x] **Automatically Pack New Scene Files (compact structure):** `SceneSettingsConfig::auto_pack_compact` + `pack_scene_compact` (.sifz/.sfg) e caixa no popover **Espaço de Trabalho**
- [x] **Auto-Save (interval, inactivity, ask before):** `AutoSavePrefs` (`enabled`, `interval_minutes`, `inactivity_seconds`, `ask_before_save`) persistido em XML
- [x] **Interface colour editing (Edit Colours):** `WorkspacePrefsManager::{set_interface_color, get_interface_color}` personalizando papéis de cor (`window_bg`, `panel_bg`, `accent`, `timeline_kf`)
- [x] **Editors Always on Top, Close Previous Editors:** Opções `editors_always_on_top()` e `close_previous_editors()` persistidas em XML
- [x] **Flat Tool Toolbar:** Opção `flat_tool_toolbar()` configurável no popover **Espaço de Trabalho** e persistida em XML
- [x] **Levels of Undo:** Limite configurável `set_levels_of_undo(1..10000)` no popover **Espaço de Trabalho** e persistido em XML
- [x] **Touch gestures (zoom, invert scroll, sensitivity):** `TouchGesturePrefs` (`pinch_zoom_enabled`, `invert_scroll`, `pan_sensitivity`, `zoom_sensitivity`) com toggle no popover e persistência XML
- [x] **Antialiasing Quality and Exponent:** `PreviewRenderPrefs::{aa_quality, aa_exponent}` persistidos em XML
- [x] **OpenGL: Smooth Textures and Mipmapping:** Chaves globais `PreviewRenderPrefs::{smooth_textures, mipmapping}`
- [x] **OpenGL Preview Settings presets (Quality, Performance, Default, custom):** `apply_opengl_preview_preset` (`OGL_PRESET_DEFAULT`, `OGL_PRESET_QUALITY`, `OGL_PRESET_PERFORMANCE`, `OGL_PRESET_CUSTOM`) + seletor no popover
- [x] **Enable Textures in Pencil Lines and Variable Line Thickness in preview:** Chaves `PreviewRenderPrefs::{enable_pencil_textures, enable_variable_line_thickness}`
- [x] **Effects in preview (Tone, Highlight, Cutter, Blend, Colour Override, Glue):** Chaves individuais `fx_tone`, `fx_highlight`, `fx_cutter`, `fx_blend`, `fx_colour_override` e `fx_glue` em `PreviewRenderPrefs`
- [x] **Blur Quality in preview (Best to Best Performance):** Escala `PreviewRenderPrefs::blur_quality_preview` (0..100) persistida em XML
- [x] **Render View: Blur, Line Texture and Focus previews:** Chaves `render_view_blur`, `render_view_line_texture` e `render_view_focus` em `PreviewRenderPrefs`
- [x] **Scene Settings dialog (resolution, alignment, frame rate, drawing resolution, advanced):** `SceneSettingsConfig` + `apply_scene_settings` sincronizando resolução, fps, FOV, regra de alinhamento e densidade bitmap %
- [x] **Welcome screen (create, recent scenes, tutorials, support):** `WelcomeScreenConfig` + `record_recent_scene` mantendo histórico recente, criação e links de tutoriais/suporte
- [x] **Resolution presets and custom resolutions (name, size, field of view, frame rate):** `ResolutionPreset` com presets de fábrica (`HDTV_1080p24`, `720p`, `4K_UHD`, `Cinema_2K`, `Square_1080`) e `add_resolution_preset` customizável
- [x] **Compact File Structure (vdb):** `pack_scene_compact` gravando pacote compactado da cena
- [x] **Scene folder structure (annotation, audio, elements, frames, palette-library, stage, timings):** `WorkspacePrefsManager::{scaffold_scene_folders, validate_scene_folder_structure}` criando e validando a árvore completa de 7 pastas
- [x] **Autosave in Stand Alone:** `AutoSavePrefs::standalone_autosave` ativo por padrão integrado à recuperação do documento
- [x] **Check Files (verify drawings and palettes):** `WorkspacePrefsManager::check_files` verificando todas as referências externas de imagem/som e listando arquivos ausentes + botão **Verificar Arquivos**
- [x] **Naming conventions and file storage structure:** Validador `validate_scene_folder_structure` alinhado ao modelo `templates/production` e às 7 pastas padrão de cena
