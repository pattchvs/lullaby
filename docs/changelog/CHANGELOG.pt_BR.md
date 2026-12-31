# Novidades do Lullaby

<!-- Aparece em Ajuda > Novidades. Uma seção por versão, a mais nova primeiro, com a versão de LULLABY_VERSION no CMakeLists.txt. CHANGELOG.en.md tem os mesmos itens na mesma ordem. Escreva para quem anima: nomes de menu, não de código. -->

## 0.10.0 · Pérola

A interface inteira foi redesenhada para deixar o desenho no centro.

### Destaques
- {wave animation} **O tempo virou onda**: Você vê o movimento sem abrir as curvas.
- {xsheet xsheet} **Xsheet de verdade**: A folha de exposição fica ao lado do desenho.
- {nodes rig} **Nós em tela grande**: O rig ganhou uma área de trabalho só dele.

### Novo
- {wave animation} **Linha do tempo em onda**: Cada camada mostra a curva do movimento. Lua cheia é keyframe, meia-lua é breakdown.
- {xsheet xsheet} **Xsheet ao lado do desenho**: Uma coluna por camada, com fala, boca e exposição na mesma folha.
- {bones rig} **Área de trabalho de Rig**: Pegs, deformadores e composição em tela grande, com os ossos na câmera.
- {focus drawing} **Desenho em foco**: A tecla Tab esconde a interface e deixa só o canvas, o pincel e as cores.
- {moon calm} **Tema calmo**: Pouco contraste e pouca cor, para as sessões longas.
- {layers compositing} **Tela de Composição**: Efeitos, câmera, profundidade e o antes e depois lado a lado.
- {mic sound} **Tela de Som e lip sync**: Bocas, fala e trilhas na mesma tela, com cortar, aparar, fade e gravar.

### Melhorado
- {options animation} **Opções só da ferramenta ativa**: O painel cheio de controles virou uma linha curta ao lado das ferramentas.
- {export export} **Exportar em um painel só**: Formato, tamanho, intervalo, destino e progresso no mesmo lugar.
- {panels animation} **Painéis com nome**: Cor, Biblioteca, Som e Câmera têm ícone e rótulo.
- {menu} **Menus reorganizados**: Camada e Animação agora reúnem o que faz sentido junto.
- {info} **Avisos que não travam**: O aviso aparece no painel a que se refere, e você continua trabalhando.

### Corrigido
- {sun light} **Tema claro completo**: A linha do tempo ficou clara e os ícones voltaram a ter contraste.
- {screen} **Botões que sumiam**: Nenhum comando some mais em telas de 1366 × 768.
- {text} **Tudo em português**: Rótulos em inglês saíram dos menus. Ficaram só os termos do mercado.

## 0.9.0 · Exportar, vetorizar, símbolos e correções

### Exportar
- **Arquivo > Exportar vídeo ou imagens**: MP4, MOV (ProRes), WebM, GIF, sequências PNG, TGA, TIFF e PSD, e sprite sheet. Abre o diálogo de render com o formato pronto.
- Vídeos com som saem com o áudio certo para cada formato, e exportar com som não trava mais.

### Importar
- **Arquivo > Vetorizar imagem...**: transforma um desenho em formas vetoriais de verdade, com furos (um anel continua com o buraco), agrupadas e prontas para desfazer.
- Importa também vídeos .m4v, .webm e .mkv.

### Símbolos
- **Biblioteca > Criar símbolo da seleção**: o desenho fica guardado uma vez no arquivo, e cada cópia mostra o mesmo desenho. **Editar símbolo** abre o símbolo numa aba; a mudança aparece em todas as cópias.
- Os símbolos continuam símbolos depois de reabrir o arquivo. **Remover símbolos sem uso** apaga do arquivo o que nenhuma camada usa. Tudo pode ser desfeito.

### Vista
- **Girar a vista** gira o palco inteiro: desenho, alças, grade e guias. Desenhar e arrastar seguem a vista girada.
- Quando a barra de ferramentas da câmera fica estreita, os botões que não cabem (Câmera, Partículas, Som, Biblioteca...) aparecem no menu ⌄ do fim da barra.

### Partículas
- As predefinições Chuva, Neve, Enxame e Confete vêm com direção, rotação, cor e tamanho próprios. O painel ajusta a camada de partículas selecionada, e cada ajuste pode ser desfeito.

### Português
- Os nomes de camadas, parâmetros e avisos agora aparecem traduzidos. Antes, os textos do núcleo ficavam sempre em inglês.
- Termos revistos: os termos padrão da animação ficam em inglês (keyframe, onion skin, scrub, ease in e ease out, lip sync); Limitado e Área segura no lugar de "Preso" e "Máscara".

### Correções
- Sair da ferramenta Transformar (tecla T) não fecha mais o programa.
- O aviso de arquivo antigo aparece uma vez só e em português.
- Espaço de trabalho mostra só o que funciona: salvamento automático (o mesmo das Preferências), Verificar arquivos (procura em toda a cena) e atalhos.

## 0.8.2 · Linha do tempo, keyframes e curvas

### Quadros
- **Inserir e remover quadros** em todas as camadas de uma vez (Tela > Inserir quadros... e Remover quadros...): antes ou depois do quadro atual, no começo ou no fim. Keyframes, desenhos, marcadores, anotações e sons andam juntos.
- **Remover quadros da faixa de reprodução** (menu Tela): tira da cena o que está dentro da faixa.
- Os dois comandos também estão no menu da Linha do tempo.
- Uma **linha vermelha** na régua de tempo mostra onde a cena acaba.

### Marcadores de cena
- Os keyframes da cena agora são **marcadores com cor, duração e nota**. A régua mostra a cor, uma faixa com a duração e, ao passar o mouse, a nota.
- O painel Keyframes lista os marcadores com cor e nota.

### Keyframes
- Novo **menu Animação**. Os comandos valem para todos os valores animados das camadas selecionadas, na faixa de reprodução se ela estiver ligada, ou na cena inteira.
- Os comandos **avisam o que fizeram**, ou o que falta, em uma mensagem sobre o palco. Vale para o menu Animação, o Xsheet, a Visualização de Nós, os desenhos e o Cortador.
- **Adicionar keyframe (F6)**: grava todos os valores animados da seleção.
- **Keyframe anterior e próximo da seleção**: teclas ; e '.
- **Keyframes de stop-motion** e **Keyframes de movimento**: seguram a pose até o próximo keyframe ou voltam ao movimento.
- **Passos**: de dois em dois, três em três, quatro em quatro ou qualquer número de quadros, com quadro inicial e final.
- **Redefinir**, **Resetar tudo** e **Resetar tudo exceto Z** devolvem a pose. **Limpar todos os valores** tira a animação.
- **Espelhar na horizontal** e **Espelhar na vertical**.
- **Animar a faixa do onion skin**: uma edição move também os keyframes que o onion skin cobre.
- Com o modo de animação desligado, editar um valor animado pergunta se você quer **deslocar a animação inteira**.
- Preferências > Edição: guardar o valor antigo em um keyframe no primeiro quadro, keyframes constantes na Profundidade Z e os padrões de tensão, continuidade e viés.

### Ease
- **Ease rápido, médio, lento ou nenhum** com um clique, em vários valores de uma vez.
- Entrada e saída são **independentes**: use os menus Ease in e Ease out, ou **Definir ease...** para a força exata.

### Mudar ritmo
- **Animação > Mudar ritmo...**: escolha quais quadros tocar e em quantos quadros da cena. Uma curva só muda o ritmo de camadas inteiras, e nenhum keyframe de dentro delas sai do lugar.
- Novo nó **Mudar ritmo** na Visualização de Nós: muda o ritmo de tudo que entra nele (desenhos, Pegs e efeitos). Os outros ramos seguem no tempo normal.
- Novo nó **Mudar ritmo da transformação**: muda só o ritmo do movimento de um Peg ou deformador.
- Mudar ritmo... em um desenho ou Peg de um grafo de nós cria o nó já ligado e abre a curva dele.

### Trajetória
- **Mostrar trajetória (Shift+F11)**: o caminho da camada no palco, com um ponto por quadro e um quadrado por keyframe. Arraste um keyframe, ou clique nele para ir ao quadro.
- Botão direito em um keyframe do caminho: **Movimento linear**, **Canto** ou **Suave**.
- **Pontos de controle**: botão direito no caminho > Adicionar ponto de controle. Eles moldam a trajetória sem ficar presos a um quadro.

### Painel Gráficos
- **Alças de ease** nos pontos selecionados e campos com a entrada e a saída em quadros.
- Botões **Reta**, **Canto** e **Suave**.
- Botão **Exibir**: filtros de movimento, rotação, escala e inclinação, curva de velocidade, grade, quadro atual e Z constante.
- Escolha o que o painel mostra: carregar a seleção sozinho, ou carregar, adicionar e remover valores.
- **Mostrar nos gráficos** no menu de qualquer valor.
- Teclado: Alt+seta para os lados escolhe o keyframe, Alt+Shift+seta escolhe a alça e as setas mudam a alça.

### Painel Coordenadas
- Painel novo (Janela > Coordenadas) com o keyframe do quadro atual: valor, tempo, interpolação, tensão, continuidade, viés e ease. Vai ao anterior ou ao próximo, adiciona e remove.
- **Aplicar na hora**: muda a cena a cada edição ou espera o botão Aplicar.

### Tipos de valor e funções
- **Animação > Tipos de valor**: posição com X e Y juntos ou separados; escala travada, junta ou separada. Os keyframes ficam.
- Menu de um valor > **Função**: crie uma trajetória, uma Bezier ou uma suavidade e use a mesma em vários valores.
- O painel Biblioteca lista as funções, com filtro por tipo.
- **Expressões**: Função > Nova expressão... calcula um valor com uma fórmula, como `base + sin(currentFrame * 10)`. As fórmulas leem outros valores em qualquer quadro, e a janela mostra o resultado, ou o erro, enquanto você digita.

### Linha do tempo
- Botão **Mostrar**: mostra ou esconde grupos, efeitos, sons e nós desconectados.
- **Ondas do som** nas linhas dos sons.
- **Centralizar na seleção (O)**: acha a camada selecionada, mesmo dentro de grupos fechados.

### Sobre o Lullaby
- Esta janela: abre uma vez a cada versão nova e fica sempre em Ajuda > Novidades.

### Bom saber
- No Mudar ritmo, as alças no palco e os keyframes novos usam o tempo da cena, não o quadro que está aparecendo.
- Depois do último keyframe de uma curva de Mudar ritmo, a imagem fica parada. Estenda a curva se a cena crescer.
- Nós → Pilha descarta os nós de Mudar ritmo e os efeitos.
- Cenas com os nós de Mudar ritmo ou com expressões precisam do Lullaby. O Synfig não conhece esses recursos.

## 0.8.1 · Tudo desde o Synfig

### Xsheet e Linha do tempo
- Painel **Xsheet**: exposições, sequências, ciclos, modo de inserção, desenhos novos e células para arrastar.
- Colunas de anotação, som, função e desenho bitmap, colunas em sincronia, clones que dividem os desenhos e impressão.
- Painel **Linha do tempo** com blocos de exposição, miniaturas e lista de desenhos sem uso.
- Painel **Troca de desenhos**: troque pela miniatura ou com Ctrl+[ e Ctrl+].

### Visualização de Nós
- **Visualização de Nós**: Pegs, desenhos, Composites, Cutters, deformadores e efeitos como desfoque, brilho, sombra, Tone, Highlight e troca de cores.
- Criar um nó já cria a camada dele. Copie, clone, espelhe, insira em um fio e refaça ligações com o mouse.
- Propriedades dos nós com keyframes.
- Grupos com portas nomeadas, painéis de fundo, cores, dobras nos fios e busca.
- **Pilha → Nós** e **Nós → Pilha** transformam uma cena comum em grafo de nós e de volta.
- Selecione e mova as peças no palco. Alt e as setas vão ao pai, ao filho e aos irmãos.

### Rigs
- **Deformador de curva** criado clicando sobre o desenho, com outros desenhos presos na ponta.
- **Junta rápida (J)** esconde a linha onde dois desenhos se encontram.
- Um pivô para cada desenho, com a ferramenta Pivô (Shift+P).
- IK para braços e pernas.
- Salve rigs como modelos e insira em outras cenas.

### Desenho
- Camadas de arte de base, cor, linha e sobreposição.
- **Borracha (Shift+E)** e **cortador (Shift+C)** vetoriais.
- Pinte com um clique as áreas fechadas por linhas, mesmo com pequenas frestas.
- Linhas com textura de lápis, giz, pincel seco e carvão.
- Animação bitmap quadro a quadro. A ferramenta Pincel ainda depende dos recursos experimentais, nas preferências.
- Onion skin com cores, atenuação e só contorno, e **Shift & Trace**.

### Plugins
- Lip sync a partir do áudio, câmera multiplano, controles, pose intermediária, troca de pai, paletas ligadas e troca de paleta.
- **Importação de cenas do Toon Boom Harmony (.xstage)**, com nós e deformadores.
- Xsheet em CSV, sprite sheets e limpeza de cena.
- Painéis **Console Python** e **Grafo de Valores**.

### Efeitos, velocidade e sistema
- Partículas para chuva, neve e poeira.
- Render na placa de vídeo (Metal, Direct3D 12 e Vulkan). Computadores sem placa usam o processador.
- Área de trabalho mais rápida, com cópias leves das imagens grandes.
- Zoom e deslocamento com o trackpad.
- Render dividido e tarefas do Flamenco para render farm.
- Pacotes para Windows, Linux e macOS, temas claro e escuro, em português e inglês.
