# Lullaby: plano de implementação para o Claude Code

Versão de 6 de dezembro de 2026

## Objetivo e contexto

O Lullaby é uma versão do Synfig Studio mantida pelo estúdio, com nome e marca próprios, para chegar ao nível do Toon Boom Harmony no trabalho diário sem perder a leveza. Este documento é a fila de trabalho do Claude Code: 73 tarefas em 9 fases, cada uma com o que fazer, onde mexer e como saber que terminou.

- **Ponto de partida:** o repositório oficial github.com/synfig/synfig (C++ com gtkmm no synfig-studio, motor de render no synfig-core, plugins em Python 3). Versões de referência: 1.4.5 estável e 1.5.5 de desenvolvimento. O Synfig roda em Windows, Linux e macOS, e o Lullaby continua nos três.
- **Licença:** GPL-3.0. Todo código do Lullaby que mexe no programa fica GPL-3.0. Os avisos de copyright do Synfig ficam intactos, e a tela Sobre diz que o Lullaby deriva do Synfig Studio.
- **Marca:** nome Lullaby, azul #73A7B3, rosa #E596C4, tinta #1F3A42, creme #FFF7EE, fontes Fredoka (títulos) e Nunito (interface). A folha da marca está em [brand/BRAND.md](../brand/BRAND.md).
- **Análise de fundo:** cada ferramenta abaixo está explicada em [docs/HARMONY-GAP.md](HARMONY-GAP.md). Os números entre parênteses nas tarefas (por exemplo, "guia 11") apontam para o item correspondente lá.

**Pronto, para o projeto todo:** o estúdio faz uma série no Lullaby, e as tarefas que mais repete (rig de personagem, lip sync de 30 segundos, animar um plano, renderizar e entregar) levam no Lullaby o mesmo tempo ou menos que no Harmony, sem o benchmark piorar.

## Regras de trabalho para o Claude Code

Estas regras valem para todas as tarefas. Elas também estão no CLAUDE.md do fim deste documento.

1. **Uma tarefa por vez, na ordem da tabela.** Só comece uma tarefa quando as dependências dela estiverem prontas.
2. **Um branch e um pull request por tarefa**, com o ID no nome (`t1.2-lipsync-audio`). O PR descreve o que mudou, como testar e se o critério de aceite foi cumprido.
3. **Plugin antes de core.** Se a tarefa pode ser feita como plugin Python sobre o .sif, ela é feita assim. Só mexa em C++ quando a tarefa pedir.
4. **O formato .sif não quebra.** Uma cena salva no Synfig 1.4 abre no Lullaby, e uma cena do Lullaby que não usa recursos novos abre no Synfig. Camadas e conversores novos usam nomes próprios com prefixo `lullaby_`, para o Synfig ignorar o que não conhece.
5. **Teste antes de entregar.** Cada tarefa traz testes automatizados (pytest para plugins, os testes do projeto para C++). Cenas de teste ficam em `tests/scenes/` e são pequenas.
6. **O benchmark não piora.** Depois da tarefa T0.3, todo PR roda o benchmark. Piora acima de 10% em qualquer medida bloqueia o PR, a menos que o PR explique e alguém do estúdio aprove.
7. **Mudanças úteis para o Synfig vão para o Synfig.** Correções e recursos do core que não dependem da marca são preparados também como PR para o repositório oficial. Isso diminui o código que o estúdio mantém sozinho.
8. **Pergunte antes de decisões caras.** Mudar o formato de arquivo, trocar biblioteca de interface, apagar código do Synfig ou tudo que não dá para desfazer depois do merge espera aprovação.
9. **Escreva em português para o estúdio e em inglês no código.** Comentários, nomes e mensagens de commit em inglês, como no Synfig. Textos de interface passam pelo sistema de tradução existente, com português e inglês.
10. **Windows, Linux e macOS, sempre.** Uma tarefa só termina quando compila e passa nos testes da CI nos três sistemas. Caminhos de arquivo, chamadas de processo e bibliotecas novas têm que funcionar nos três; nada de atalho que só existe num sistema.
11. **Leve em máquina antiga.** O Lullaby roda bem num Linux com 4 GB de RAM, processador antigo e GPU antiga ou nenhuma (decisão do estúdio, 2026-12-08). Todo cache tem limite, todo recurso de GPU tem caminho pela CPU e nenhuma opção de compilação exige processador novo. Referência medida em 2026-12-08, com a cena de acting importada, sem GPU, 2 núcleos e limite de 2 GB: 683 MB ao abrir, 920 MB depois de tocar, 566 MB para renderizar um quadro em 1080p. Antes da T6.5, o benchmark passa a medir também o pico de memória, e o cache do preview (até 640 MB) passa a se ajustar à RAM da máquina.

## Ordem de execução

As tarefas seguem a ordem da tabela. Cada fase termina num portão, e a fase seguinte só começa depois que alguém do estúdio confirma que ele foi cumprido.

| ID | Tarefa | Tipo | Depende de | Guia |
| --- | --- | --- | --- | --- |
| T0.1 | Fork, build com CMake e CI | Infra | — | — |
| T0.2 | Rebrand para Lullaby | C++ e assets | T0.1 | — |
| T0.3 | Benchmark de cenas | Python e CI | T0.1 | Plano |
| T0.4 | Biblioteca lullaby\_sif | Python | T0.1 | 21 |
| T0.5 | Git LFS, render em lote e job do Flamenco | Python e infra | T0.1 | 19, 20 |
| **Portão 0** | Cenas reais do estúdio abrem, renderizam na farm e estão no Git |  |  |  |
| T1.1 | Vincular e trocar paleta | Plugin | T0.4 | 11 |
| T1.2 | Lip sync a partir do áudio | Plugin de importação | T0.4 | 6 |
| T1.3 | Camera rig com multiplano | Plugin | T0.4 | 14 |
| T1.4 | Xsheet por planilha CSV | Plugins de importação e exportação | T0.4 | 7 |
| T1.5 | Controles (joystick, slider, grade de poses) | Plugin | T0.4 | 2 |
| T1.6 | Breakdown | Plugin | T0.4 | 5 |
| T1.7 | Troca de pai (constraint) | Plugin | T0.4 | 4 |
| T1.8 | Importar cenas do Harmony (.xstage) | Plugin de importação | T0.4, T1.1, T1.4 | 24 |
| T1.9 | Templates e limpeza de cena | Plugins | T0.4 | 23 |
| T1.10 | Exportar sprite sheet | Plugin de exportação | T0.4, T0.5 | 22 |
| **Portão 1** | Um curta-piloto feito inteiro no Lullaby |  |  |  |
| T2.1 | Desempenho da área de trabalho | C++ | T0.3 | Plano |
| T2.2 | Conversor de IK | C++ | T0.2 | 3 |
| T2.3 | Painel Xsheet | C++ (GTK) | T1.4 | 7 |
| T2.4 | Python embutido com API ao vivo | C++ e Python | T0.4 | 21 |
| T2.5 | Onion skin avançado e Shift & Trace | C++ (GTK) | T2.1 | 8 |
| T2.6 | Painel de grafo de valores | C++ (GTK) | T2.4 | 13 |
| **Portão 2** | As tarefas cronometradas levam no Lullaby o mesmo tempo ou menos que no Harmony |  |  |  |
| T3.1 | Camada de animação raster | C++ | T2.5 | 9 |
| T3.2 | Câmera no core | C++ | T1.3, T2.1 | 14 |
| T3.3 | Camada Curve Deformer | C++ | T2.1 | 1 |
| T3.4 | Camada de partículas | C++ | T2.1 | 15 |
| T3.5 | Camada de linha texturizada | C++ | T2.1 | 10 |
| T3.6 | Estudo de render por GPU | Pesquisa e protótipo | T2.1 | Plano |
| **Portão 3** | Uma série em produção no Lullaby |  |  |  |
| T4.1 | Formato de grafo de compositing (compatível com .sif) | Arquitetura e C++ | T2.6, T3.2 | 13 |
| T4.2 | Avaliador de grafo no motor Cobra | C++ | T4.1 | 13 |
| T4.3 | Editor visual Node View (estilo Harmony Premium) | C++ (GTK) | T2.6, T4.2 | 13 |
| T4.4 | Biblioteca de nós de compositing e efeitos | C++ | T4.2 | 13, 16 |
| T4.5 | Conversor pilha ↔ Node View e importação de nós (.xstage) | C++ e Python | T1.8, T4.3, T4.4 | 13, 24 |
| **Portão 4** | Rigs e compositing completos na Node View, no fluxo do Harmony Premium |  |  |  |
| T5.1 | Nós Peg e Drawing com camadas prontas | C++ | T4.3 | 13 |
| T5.2 | Seletor de camada de arte | C++ (GTK) | T5.1 | 13 |
| T5.3 | Criar deformador de curva na tela | C++ (GTK) | T3.3, T5.1 | 1 |
| T5.4 | Juntas rápidas com Auto-Patch | C++ (GTK) | T5.1, T5.2 | 13 |
| T5.5 | Salvar e reusar rigs de nós | Plugin | T1.9, T5.3 | 23 |
| T5.6 | Peças que seguem a ponta do deformador | C++ | T5.3 | 1 |
| T5.7 | Balde de tinta que preenche áreas fechadas por linhas | C++ (GTK) | T5.2 | 10 |
| **Portão 5** | Um personagem com braço, mão, rabo, boca e piscada montado do zero só pela interface |  |  |  |
| T6.1 | Edição rápida de nós | C++ (GTK) | T5.7 | 13 |
| T6.2 | Propriedades dos nós, com animação | Arquitetura e C++ | T6.1 | 13 |
| T6.3 | Seleção ligada ao palco | C++ (GTK) | T6.1 | 13 |
| T6.4 | Grupos e organização da rede | C++ (GTK) | T6.1 | 13 |
| T7.1 | Borracha e cortador vetoriais (adiantada) | C++ (GTK) | T5.2, T5.7 | 10 |
| T7.2 | Painel de troca de desenhos (adiantada) | C++ (GTK) | T5.1, T6.3 | 13 |
| T7.3 | Pivô por desenho (adiantada) | C++ | T6.3, T7.2 | 13 |
| T6.5 | Mesclagem, máscaras e visibilidade | C++ | T6.2 | 13, 16 |
| T6.6 | Biblioteca de efeitos | C++ | T6.5 | 16 |
| T6.7 | Nós de transformação | C++ | T6.2 | 4 |
| T6.8 | Deformadores completos | C++ | T5.6, T6.2 | 1 |
| T6.9 | Controles dentro do rig | C++ e Python | T6.2, T6.3, T1.5 | 2 |
| T6.10 | Saídas, cache e desempenho | C++ | T6.4 | 13 |
| T6.11 | Tinta ligada às linhas | C++ | T5.7 | 10, 11 |
| **Portão 6** | Um braço completo refeito, espelhado e animado em tempo igual ou menor que no Harmony |  |  |  |
| T7.4 | Mesa de luz | C++ (GTK) | T2.5, T5.2 | 8 |
| T7.5 | Guias de desenho | C++ (GTK) | T5.2 | 10 |
| T7.6 | Colar especial e ciclos | C++ (GTK) | T2.3, T6.1 | 5, 7 |
| T7.7 | Morphing entre desenhos | C++ | T7.2 | 10 |
| T7.8 | Pintura avançada | C++ (GTK) | T5.7, T6.11 | 10, 11 |
| **Portão 7** | Uma cena de cut-out e uma de quadro a quadro feitas do desenho ao render só no Lullaby |  |  |  |

Dentro de uma fase, tarefas sem dependência entre si podem correr em paralelo, cada uma no seu branch.

## Fase 0: Base

A fase 0 não entrega nada visível para o animador, mas sem ela as outras não têm como ser testadas nem medidas. Termina quando cenas reais do estúdio abrem no Lullaby, renderizam na farm e estão versionadas no Git.

### T0.1 · Fork, build com CMake e CI

**Objetivo:** um repositório do estúdio que compila o Synfig do código-fonte em Windows, Linux e macOS, automaticamente, a cada PR.

**Passos:**

1. Criar o fork de github.com/synfig/synfig e um remoto `upstream` apontando para o oficial.
2. Compilar com CMake (disponível desde a 1.5.0) e documentar as dependências em `docs/build.md`.
3. Configurar a CI (GitHub Actions) com três jobs, Windows, Linux e macOS (Apple Silicon), que compilam, rodam os testes já existentes no repositório e geram o pacote de cada sistema: instalador para Windows, AppImage para Linux e .dmg para macOS.
4. Criar `scripts/sync-upstream.sh`, que traz as mudanças do oficial para um branch e abre PR.

**Aceite:** a CI fica verde nos três sistemas, e o pacote de cada um instala e abre uma cena de exemplo do Synfig.

**Decisão do estúdio:** para o macOS abrir o Lullaby sem aviso de segurança, o app precisa ser assinado e notarizado com uma conta paga do Apple Developer Program. Sem ela, o .dmg funciona, mas cada pessoa tem que liberar o app à mão nas configurações do Mac.

### T0.2 · Rebrand para Lullaby

**Objetivo:** o programa aparece como Lullaby para o usuário, sem quebrar compatibilidade com o Synfig.

**Muda:** nome na janela e nos menus, ícone do app (lua com onda, da folha da marca), tela de abertura, tela Sobre, nome dos executáveis (`lullaby` para a interface e `lullaby-render` para a linha de comando), pasta de configuração (`~/.config/lullaby` no Linux, %APPDATA%\\Lullaby no Windows e \~/Library/Application Support/Lullaby no macOS), cores do tema escuro e claro a partir da paleta.

**Não muda:** extensões .sif, .sifz e .sfg, nomes internos de classes e namespaces (`synfig::`), e a estrutura de pastas do código. Isso mantém o merge do oficial barato.

**Passos:**

1. Centralizar o nome do produto numa constante e trocar as strings visíveis por ela.
2. Gerar os ícones em todos os tamanhos a partir do SVG da marca.
3. Escrever a tela Sobre com o aviso "Baseado no Synfig Studio", a lista de autores do Synfig e o texto da GPL-3.0.
4. Na primeira execução, oferecer importar as preferências e os plugins da pasta do Synfig.

**Aceite:** nenhuma string "Synfig" visível na interface, fora da tela Sobre; Lullaby e Synfig instalados lado a lado não interferem um no outro, nos três sistemas.

### T0.3 · Benchmark de cenas

**Objetivo:** medir o desempenho a cada PR, para o programa continuar leve.

**Medidas, por cena:**

- **Tempo para abrir:** carregar o arquivo e montar o canvas.
- **Render por quadro:** segundos por quadro na resolução final, pela linha de comando.
- **Atualização da área de trabalho:** milissegundos para renderizar um quadro na qualidade de pré-visualização. É o que define se o scrub é suave.

**Passos:**

1. Montar `bench/scenes/` com 5 a 10 cenas: 3 do estúdio (escolhidas pelo estúdio) e as demais sintéticas (cut-out com 200 camadas, cena com imagens grandes, cena com muitos blurs).
2. Escrever `bench/run.py`, que roda cada cena 3 vezes e grava a mediana num JSON.
3. Para a terceira medida, escrever um pequeno executável C++ em `bench/` que usa o synfig-core para renderizar um quadro na resolução da área de trabalho.
4. Na CI, comparar com o resultado do branch principal e marcar o PR quando alguma medida piorar mais de 10%.

**Aceite:** o benchmark roda na CI em menos de 15 minutos e mostra no PR uma tabela com antes e depois.

**Nos três sistemas:** o benchmark roda a cada PR no Linux, que é o executor mais estável da CI, e uma vez por sprint no Windows e no macOS, em máquinas do estúdio. Uma piora que aparece num sistema só também bloqueia.

### T0.4 · Biblioteca lullaby\_sif

**Objetivo:** uma biblioteca Python que todos os plugins usam, para ninguém reescrever o mesmo código de XML.

**Funções:** abrir e salvar .sif, .sifz e .sfg; achar camadas por nome, tipo ou caminho; ler e escrever waypoints com tipo de interpolação; criar conversores (Linear, Scale, Composite, Switch, Time Loop, Random, Bone Link); exportar valores para a Library e ligar parâmetros a eles; criar grupos, Switch Groups, camadas de som e de imagem; ler FPS, duração e tamanho do canvas.

**Também entra:**

- **Diálogos simples em tkinter**, para plugins pedirem números, arquivos e listas enquanto o Lullaby não tem interface para plugins (T2.4).
- **Um gerador de plugin novo**, com plugin.xml, script e teste de exemplo.

**Passos:**

1. Criar o pacote em `plugins/lib/lullaby_sif/`, com lxml.
2. Escrever testes com cenas pequenas em `tests/scenes/`, incluindo ida e volta: abrir e salvar sem mudar nada tem que gerar um arquivo equivalente.
3. Documentar cada função com exemplo.

**Aceite:** cobertura de testes acima de 80%, e ida e volta sem perda em todas as cenas do benchmark.

### T0.5 · Git LFS, render em lote e Flamenco

**Objetivo:** cenas versionadas e render distribuído entre as máquinas do estúdio.

**Passos:**

1. Criar um modelo de repositório de produção, com `.gitattributes` que manda imagens, áudio, vídeo e arquivos de pintura para o Git LFS. As cenas ficam em .sif sem compressão, para o Git mostrar as diferenças.
2. Escrever `tools/render_split.py`, que divide uma cena em blocos de quadros, roda o `lullaby-render` em cada bloco (opções de início, fim, saída e threads) e junta tudo com FFmpeg.
3. Escrever um tipo de job do Flamenco (`flamenco/lullaby-render.js`) que faz a mesma divisão usando o comando genérico exec, com um job final de FFmpeg.
4. Documentar como instalar o gerenciador e os workers do Flamenco.

**Aceite:** uma cena de 1 minuto renderiza em 3 máquinas pelo Flamenco, e o vídeo final é igual, quadro a quadro, ao render feito numa máquina só.

**Portão 0:** o estúdio confirma que suas cenas reais abrem, renderizam pela farm e estão no Git.

## Fase 1: Plugins

A fase 1 entrega o que o animador mais sente no dia a dia, sem tocar no C++. Todos os plugins ficam em `plugins/<nome>/`, usam a lullaby\_sif e vêm com teste em pytest que roda o plugin numa cena de `tests/scenes/` e confere o .sif resultante. Termina quando o estúdio faz um curta-piloto inteiro no Lullaby.

### T1.1 · Vincular e trocar paleta (guia 11)

**Faz:** "Vincular paleta" lê uma paleta (.gpl do GIMP ou a do Synfig), exporta um valor por cor na Library e troca toda cor igual na cena por um link para o valor, com tolerância configurável. "Trocar paleta" reescreve os valores exportados com outra paleta (noite, sombra), sem tocar nos desenhos.

**Aceite:** mudar uma cor exportada recolore todas as regiões e linhas que tinham essa cor; trocar a paleta duas vezes e voltar à primeira devolve a cena original.

### T1.2 · Lip sync a partir do áudio (guia 6)

**Faz:** plugin de importação para .wav e .ogg. Chama o executável do Rhubarb Lip Sync por subprocess, achando a versão certa para Windows, Linux ou macOS, com o FPS da cena e cria, num grupo só, a camada de som, a Switch Group animada e uma boca vazia para cada forma (A, B, C, D, E, F, G, H e X). Um diálogo pede o quadro em que a fala começa (vira Time Offset do grupo) e um arquivo opcional que traduz as letras do Rhubarb para os nomes das bocas do rig.

**Aceite:** importar um .wav de 30 segundos gera a boca sincronizada sem nenhum passo fora do Lullaby; duas falas importadas em quadros diferentes começam nos quadros certos.

### T1.3 · Camera rig com multiplano (guia 14)

**Faz:** a partir de grupos com nome `plane_<nome>_z<profundidade>`, cria um retângulo de câmera (posição, zoom, rotação) excluído do render e liga cada plano a ele com o fator de paralaxe f / (z − z\_câmera). A cena inteira fica dentro de um grupo cuja transformação é a inversa da câmera.

**Aceite:** animar só a câmera move os planos em velocidades diferentes na proporção da profundidade; rodar o plugin de novo atualiza os fatores sem duplicar nada.

### T1.4 · Xsheet por planilha CSV (guia 7)

**Faz:** o exportador gera um CSV com uma coluna por Switch Group e uma linha por quadro, com o nome do desenho exposto. O importador lê o CSV editado e reescreve os waypoints de Active Layer Name em interpolação Constant. Uma célula vazia mantém o desenho anterior (hold).

**Aceite:** exportar e importar sem mudar nada deixa a cena igual; um CSV editado no LibreOffice muda o timing como esperado.

### T1.5 · Controles (guia 2)

**Faz:** parte do [Controller Plugin](https://github.com/veermetri05/controller-plugin), que é domínio público, e acrescenta: grade de poses N×M com interpolação bilinear; um controle ligado ao mesmo tempo a parâmetros, ossos e Switch Groups; e correção de forma pela técnica do Time Loop com duração 0 (estilo Smart Bones). Os controles ficam num canto fixo do quadro, excluídos do render.

**Aceite:** uma cabeça com grade 3×3 de poses vira entre as 9 posições arrastando um ponto só, e os pontos intermediários misturam as poses vizinhas.

### T1.6 · Breakdown (guia 5)

**Faz:** para as camadas selecionadas (ou o grupo indicado), lê os waypoints antes e depois do quadro atual e insere a pose misturada: valor = anterior + p × (seguinte − anterior). Ângulos pelo caminho mais curto, cores em espaço linear. Um diálogo pede p, aceitando valores abaixo de 0% e acima de 100% para antecipação e overshoot.

**Aceite:** com p = 50% no meio de duas poses, o resultado é igual à interpolação linear; com p = 120%, passa da pose seguinte na direção certa.

### T1.7 · Troca de pai (guia 4)

**Faz:** cria um conversor que mistura dois Bone Links (por exemplo, copo na mão esquerda e na direita) com um peso animável de 0 a 1. No quadro da troca, grava a posição no mundo e compensa o deslocamento para o objeto não pular.

**Aceite:** o objeto passa de uma mão para a outra no quadro escolhido sem salto visível.

### T1.8 · Importar cenas do Harmony (guia 24)

**Faz:** plugin de importação para .xstage. Lê o XML e cria uma Switch Group por coluna, os waypoints de exposição (mesmo formato da T1.4), os pegs como transformações de grupo e a paleta como cores exportadas (mesmo formato da T1.1). Os desenhos .tvg são opcionais: se o decodificador [cpsdqs/tvg](https://github.com/cpsdqs/tvg) estiver instalado, vira Region e Advanced Outline; se não, cada desenho vira uma camada vazia com o nome certo. Tudo que não foi traduzido (deformadores, efeitos, nós) vai para um relatório de texto ao lado da cena.

**Antes de começar:** o estúdio confirma se vai usar o decodificador de .tvg, por causa da licença do Harmony.

**Aceite:** uma cena do Harmony 21 com três colunas abre no Lullaby com o timing certo, e o relatório lista o que ficou de fora.

### T1.9 · Templates e limpeza de cena (guia 23)

**Faz:** "Inserir template" lista os .sif de uma pasta configurada e copia o escolhido para a cena, renomeando valores exportados para não colidirem. "Limpar cena" remove valores exportados sem uso, imagens importadas que nenhuma camada usa e camadas desativadas, depois de mostrar a lista e pedir confirmação.

**Aceite:** inserir o mesmo personagem duas vezes gera dois personagens independentes; limpar uma cena não muda nenhum quadro renderizado.

### T1.10 · Exportar sprite sheet (guia 22)

**Faz:** plugin de exportação que renderiza a cena pelo `lullaby-render`, monta a folha com Pillow e grava um JSON de quadros que o Godot e a Unity leem.

**Aceite:** a folha importada no Godot toca a animação igual ao render do Lullaby.

**Portão 1:** o estúdio faz um curta-piloto inteiro no Lullaby e lista o que ainda precisou do Harmony. Essa lista pode mudar a ordem da fase 2.

## Fase 2: Core

A fase 2 mexe no C++ do synfig-core e do synfig-studio. Cada tarefa começa lendo o código da área que vai mudar e propondo o desenho da solução num comentário do PR, antes de escrever código. Termina quando as tarefas cronometradas levam no Lullaby o mesmo tempo ou menos que no Harmony.

### T2.1 · Desempenho da área de trabalho

**Objetivo:** scrub e edição fluidos em cenas grandes, num computador modesto.

**Passos:**

1. Perfilar as cenas do benchmark (perf no Linux) abrindo, editando e arrastando a linha do tempo, e listar os 10 maiores gargalos num relatório no PR.
2. Atacar primeiro os pontos já conhecidos: pedidos de redesenho em excesso a cada mudança de parâmetro (juntar vários num só por quadro de tela) e uso de várias threads também fora do render em segundo plano.
3. Criar proxies: na área de trabalho, imagens importadas usam uma versão reduzida, gerada e guardada em cache; o render final usa a original.

**Aceite:** o tempo de atualização da área de trabalho cai pelo menos 30% na mediana das cenas do benchmark, sem diferença no render final.

### T2.2 · Conversor de IK (guia 3)

**Objetivo:** o animador move o alvo (mão, pé) e os ossos se ajustam.

**Passos:**

1. Ler o PR do conversor "IK Angle" publicado no fórum do Synfig e usar como base, se servir.
2. Implementar o valuenode `lullaby_ik2` em synfig-core/src/modules: entradas origem, alvo, L1, L2 e direção da dobra; saídas os dois ângulos, pela lei dos cossenos. Alvo fora de alcance estica a cadeia em linha reta.
3. Uma ação no synfig-studio, "Criar IK", que liga dois ossos selecionados ao conversor e cria o alvo.
4. Depois, numa segunda entrega: `lullaby_ik_chain` com FABRIK para cadeias longas, limites de ângulo e peso de mistura entre IK e FK.

**Aceite:** um braço de dois ossos segue o alvo em qualquer posição alcançável, sem tremer entre quadros; cenas com IK abrem no Synfig oficial mostrando a última pose gravada.

### T2.3 · Painel Xsheet (guia 7)

**Objetivo:** a Xsheet dentro do programa, sem planilha externa.

**Passos:**

1. Criar o painel em synfig-studio/src/gui/docks, no modelo do painel Timetrack: colunas = Switch Groups da cena, linhas = quadros.
2. Editar célula, arrastar para estender o hold, selecionar um bloco para copiar e colar timing.
3. Cada edição vira a ação já existente de mudar waypoint, para o desfazer funcionar. A semântica é a mesma do CSV da T1.4.

**Aceite:** cronometrar um lip sync na Xsheet e ver o resultado no canvas sem recarregar a cena; Ctrl+Z desfaz cada edição.

### T2.4 · Python embutido com API ao vivo (guia 21)

**Objetivo:** plugins que agem na cena aberta, sem o ciclo salvar, rodar e recarregar.

**Passos:**

1. Embutir o interpretador Python no synfig-studio, empacotado junto do programa nos três sistemas, e expor um módulo `lullaby` com: cena aberta, seleção, tempo atual, e as ações do próprio programa (as mesmas que o desfazer usa).
2. Um console Python num painel e um jeito de plugins criarem diálogos e painéis simples.
3. Manter os plugins antigos funcionando: o modo de "rodar sobre o arquivo" continua existindo.
4. Portar a T1.6 (Breakdown) como primeiro exemplo da API nova.

**Antes de começar:** propor a API no PR e esperar aprovação, porque ela vai ser usada por anos.

**Aceite:** o Breakdown roda na cena aberta, com pré-visualização enquanto o slider de porcentagem se move, e um Ctrl+Z desfaz tudo.

### T2.5 · Onion skin avançado e Shift & Trace (guia 8)

**Objetivo:** ferramentas de animação desenhada no nível do Harmony.

**Passos:**

1. No renderizador da área de trabalho, tingir as cópias de onion skin (passado e futuro em cores configuráveis), com curva de opacidade por distância e modo só contorno.
2. Shift & Trace: uma ferramenta que guarda, fora do documento, uma transformação temporária para cada quadro de referência, com alças de mover e girar e um botão de resetar.

**Aceite:** nada disso altera o arquivo nem o render final; o onion skin não deixa o scrub mais lento que 10% (medido pelo benchmark).

### T2.6 · Painel de grafo de valores (guia 13)

**Objetivo:** o rigger vê e edita as ligações entre conversores e valores exportados como nós e fios.

**Passos:** um painel que desenha o grafo de valuenodes da camada ou do valor selecionado, permite ligar, desligar e trocar o tipo de conversor, e destaca o caminho até o parâmetro selecionado. Pode ser feito em Python sobre a API da T2.4, se ela permitir painéis com desenho.

**Aceite:** um rig com 50 ligações aparece legível, e editar um fio muda a cena como editar no painel de parâmetros.

**Portão 2:** o estúdio cronometra as tarefas de referência no Harmony e no Lullaby, e o Lullaby empata ou ganha.

## Fase 3: Avançado

A fase 3 traz o que falta para o Lullaby fazer tudo o que o Harmony faz, com camadas novas no motor de render. Toda camada nova é um módulo em synfig-core/src/modules, escrita para o motor de render atual (Cobra), com nome `lullaby_*` e determinística: o mesmo quadro sai igual em qualquer máquina e em qualquer ordem, para funcionar na farm.

### T3.1 · Camada de animação raster (guia 9)

**Faz:** a camada `lullaby_raster_anim` guarda um bitmap por quadro dentro do container .sfg (que é zip). Pintar com o Brush Tool num quadro vazio cria o quadro; o quadro anterior fica em hold até o próximo. Conversa com o onion skin da T2.5 e com a Xsheet da T2.3 (cada camada raster é uma coluna).

**Aceite:** animar 24 quadros pintados à mão sem sair do Lullaby, com onion skin, e o arquivo .sfg reabrir igual.

### T3.2 · Câmera no core (guia 14)

**Faz:** um objeto de câmera na raiz da cena, com posição, zoom e rotação animados, que define a região renderizada. Os planos ganham profundidade (z) e a paralaxe é calculada pelo motor, não por conversores. Inclui uma vista de cima para posicionar os planos. Um botão converte cenas feitas com o plugin da T1.3.

**Aprovado pelo estúdio em 2026-12-10.** A câmera é uma camada nova com o prefixo `lullaby_`, sem mudar o que já existe. Uma cena sem câmera abre no Synfig como antes.

**Aceite:** uma cena feita com o plugin da T1.3, convertida, renderiza igual; uma cena com câmera aberta no Synfig oficial mostra o enquadramento inicial.

### T3.3 · Camada Curve Deformer (guia 1)

**Faz:** a camada de transformação `lullaby_curve_deform` recebe duas splines, repouso e animada, e leva cada ponto do que está embaixo da curva de repouso para a animada, mantendo a distância perpendicular. Serve para braços de borracha, caudas e cabelos.

**Aceite:** um braço desenhado reto dobra suavemente seguindo a curva animada, em vetor e em bitmap, mais rápido que o Curve Warp atual na mesma cena.

### T3.4 · Camada de partículas (guia 15)

**Faz:** a camada `lullaby_particles` emite partículas com taxa, velocidade, gravidade, vento, tempo de vida e variação. Cada partícula usa como desenho um canvas filho. A posição no tempo t vem de fórmula fechada (p = p0 + v·Δt + ½·g·Δt²) com sorteio de semente fixa por partícula, nunca de simulação passo a passo.

**Aceite:** chuva com 2.000 gotas; renderizar o quadro 100 sozinho dá o mesmo resultado que renderizar do 1 ao 100.

### T3.5 · Camada de linha texturizada (guia 10)

**Faz:** a camada `lullaby_textured_outline`, variação da Advanced Outline, renderiza carimbando uma imagem de ponta ao longo da curva. Parâmetros: espaçamento, variação aleatória com semente fixa, rotação pela tangente e tamanho pelos pontos de largura. Vem com um conjunto inicial de pontas (lápis, giz, pincel seco).

**Aceite:** a linha não tremula entre quadros quando a curva não muda, e o Draw Tool pode criar essa camada direto.

### T3.6 · Estudo de render por GPU

**Faz:** um estudo, não uma implementação completa. Medir onde o tempo de render vai nas cenas do benchmark, avaliar caminhos que funcionem nos três sistemas (o macOS não tem Vulkan nativo e trata o OpenGL como obsoleto, então a escolha passa por Metal, Vulkan com MoltenVK ou uma camada como WebGPU) e fazer um protótipo com as camadas que mais pesam (regiões, outlines, blur).

**Entrega:** um relatório com ganho medido no protótipo, custo estimado para o resto e recomendação de seguir ou não.

**Portão 3:** o estúdio coloca uma série em produção no Lullaby.

## Fase 4: Node View (estilo Harmony Premium — antecipada após T2.2)

> **Decisão do estúdio:** antecipada logo após T2.2 para dar suporte completo à hierarquia de Pegs, Composite Pass-Through/Bitmap, Cutter, Auto-Patch e roteamento de Art Layers do Harmony Premium antes de concluir o restante da Fase 2/3.

A fase 4 constrói uma Node View completa de rigging e compositing, funcionando no mesmo modelo do Toon Boom Harmony Premium, apoiada no motor moderno Cobra (que já compila o render como um grafo dirigido acíclico de `rendering::Task`). Toda cena clássica em pilha continua abrindo sem perda.

### T4.1 · Formato de grafo de compositing (guia 13)

**Objetivo:** representar nós, portas ordenadas e conexões multi-saída (um mesmo desenho alimentando vários efeitos ou composites) dentro do `.sif`, mantendo compatibilidade de leitura com cenas clássicas em pilha.

**Antes de começar:** mudança estrutural no formato `.sif`; propor a especificação completa num PR e esperar aprovação do estúdio (regra 8).

**Aceite:** cenas em pilha existentes abrem sem alterações; uma cena em grafo salva e reabre preservando nós, portas, posições visuais e conexões multi-saída.

### T4.2 · Avaliador de grafo no motor Cobra (guia 13)

**Objetivo:** compilar o grafo de nós diretamente em `rendering::Task` no motor Cobra, de forma determinística para funcionar na render farm.

**Faz:** avalia nós **Drawing**, **Peg**, **Deformer**, **Effect**, **Cutter/Mask** e **Composite** (modos Pass-Through e Bitmap, respeitando ordem das portas e profundidade Z), com cache de sub-árvores quando uma saída alimenta múltiplos caminhos e detecção de ciclos.

**Aceite:** renderizar o mesmo quadro em máquinas diferentes ou fora de ordem gera pixels idênticos; o benchmark não regride acima de 10% em cenas em pilha.

### T4.3 · Editor visual Node View (guia 13)

**Objetivo:** painel nativo em GTK (`synfig-studio/src/gui/docks`) com a ergonomia da Node View do Harmony Premium.

**Faz:** tela infinita com pan e zoom suaves, conectar/desconectar cabos entre portas tipadas (transformação vs imagem), menu rápido de inserção de nós por busca, ordenação de portas no Composite, agrupamento em sub-redes (*Group* com portas de entrada e saída), navegação dentro/fora de grupos, tudo integrado ao desfazer (Ctrl+Z) e sincronizado com a Timeline e a Xsheet.

**Aceite:** montar um rig com Pegs, Drawing, Cutter e Composite arrastando fios na Node View, com atualização imediata no canvas e Ctrl+Z completo.

### T4.4 · Biblioteca de nós de compositing e efeitos (guias 13 e 16)

**Objetivo:** disponibilizar os nós essenciais do fluxo diário do Harmony Premium.

**Faz:** nós *Peg*, *Composite* (Pass-Through/Bitmap), *Cutter* (normal e invertido), *Colour-Override* (integrado às paletas da T1.1), *Apply-Peg-Transformation*, *Blur*, *Glow*, *Drop Shadow*, *Tone* e *Highlight*.

**Aceite:** uma cena de personagem usando sombra projetada (*Shadow*), recorte (*Cutter*), *Tone/Highlight* e *Colour-Override* renderiza corretamente tanto na área de trabalho quanto na render farm.

### T4.5 · Conversor pilha ↔ Node View e importação de nós (.xstage) (guias 13 e 24)

**Objetivo:** integrar cenas antigas do Lullaby/Synfig e cenas vindas do Harmony Premium à Node View.

**Faz:** comando que abre qualquer cena em pilha como grafo na Node View preservando o resultado visual, e extensão do importador `.xstage` (T1.8) para reconstruir a rede de Pegs, Composites, Cutters e efeitos do Harmony diretamente como nós na Node View.

**Aceite:** converter uma cena de referência (como a Sita) para Node View produz render idêntico quadro a quadro; uma cena `.xstage` com Pegs, Cutter e Composite abre com a rede de nós montada.

**Portão 4:** o estúdio produz rigs e compositing completos na Node View do Lullaby no mesmo fluxo do Harmony Premium.

## Fase 5: Criar rigs do zero

A importação do Harmony mostra que o motor aguenta um rig completo. Esta fase entrega as ferramentas para montar um rig desses sem sair do Lullaby.

### T5.1 · Nós Peg e Drawing com camadas prontas (guia 13)

**Objetivo:** adicionar um nó e já poder desenhar e animar.

**Faz:** Drawing nasce com uma exposição e as quatro camadas de arte, ligado ao Composite; Peg nasce acima do nó selecionado; ligar e desligar fios move as camadas junto, para as alças na tela seguirem o Peg; renomear e apagar valem para o nó e a camada.

**Aceite:** criar Drawing e Peg, desenhar e mover pelo Peg, sem ligar camada à mão, com Ctrl+Z completo.

### T5.2 · Seletor de camada de arte (guia 13)

**Objetivo:** escolher Underlay, Color, Line ou Overlay e as ferramentas de desenho criarem tudo no lugar certo.

**Faz:** seletor sempre visível, com o Drawing e a exposição atuais; lápis, formas, curvas e balde desenham na camada escolhida.

**Aceite:** traço em Line Art e preenchimento em Color Art no mesmo desenho, sem mexer no painel de camadas.

### T5.3 · Criar deformador de curva na tela (guia 1)

**Objetivo:** criar um deformador clicando os pontos sobre o desenho.

**Faz:** ferramenta que, com um Drawing selecionado, cria o nó `deformer` e a camada `lullaby_curve_deform` com repouso e pose iguais; modo para ajustar o repouso.

**Aceite:** um braço criado no Lullaby dobra no cotovelo com três cliques, com linhas nítidas e Ctrl+Z completo.

### T5.4 · Juntas rápidas com Auto-Patch (guia 13)

**Objetivo:** esconder a linha da junta entre duas peças em um comando.

**Faz:** com dois ou mais Drawings selecionados, cria e liga o Auto-Patch acima deles.

**Aceite:** braço e antebraço com contorno ficam sem linha na junta, em qualquer pose.

### T5.5 · Salvar e reusar rigs de nós (guia 23)

**Objetivo:** guardar um personagem de nós como template e inserir em outra cena.

**Aceite:** o rig inserido renderiza igual ao original, com Pegs, deformadores e paleta.

### T5.6 · Peças que seguem a ponta do deformador (guia 1)

**Objetivo:** a mão acompanhar o braço que dobra, sem entortar, como no Kinematic Output do Harmony.

**Faz:** um Peg abaixo de um deformador recebe o movimento e o giro da ponta da curva; as alças seguem na tela; um comando cria o desenho já preso na ponta.

**Aceite:** dobrar o braço leva a mão junto, a mão gira no pulso, e as cenas importadas do Harmony renderizam igual.

### T5.7 · Balde de tinta (guia 10)

**Objetivo:** pintar uma área cercada por linhas com um clique.

**Faz:** acha a área fechada em volta do clique nas linhas do desenho, tolera frestas até um tamanho ajustável e cria uma forma vetorial na Color Art, um pouco por baixo da linha.

**Aceite:** um rosto desenhado com vários traços, com pequenas frestas, é pintado com um clique, sem borda branca e com Ctrl+Z.

**Portão 5:** um personagem com braço que dobra e leva a mão, rabo, troca de boca e piscada, montado do zero só pela interface.

## Fase 6: Node View a par com o Harmony

A Node View já abre e anima rigs do Harmony. Esta fase fecha o que falta para montar rigs e compor nela todos os dias. A lista veio do código atual, dos tipos de nó em 42 arquivos `.xstage` e da documentação do Harmony 20 a 27.

T6.1 a T6.3 trazem o maior ganho diário. T6.8 e T6.9 são as mais longas. Nós 3D ficam fora (guias 17 e 18).

### T6.1 · Edição rápida de nós (guia 13)

**Objetivo:** montar e alterar a rede sem desligar e religar fios à mão.

**Faz:** copiar e colar como clone (mesmos desenhos, como no Harmony) e duplicar como cópia independente, com Pegs, deformadores e animação; espelhar um membro; Alt e arrastar para encaixar um nó no fio ou tirá-lo dele; apagar no meio mantém a corrente; cortador de fios; ligar vários nós ao mesmo Composite; alinhar nós.

**Aceite:** duplicar e espelhar um braço com mão e deformador, e encaixar um Blur no fio, em menos de dez segundos cada, com um Ctrl+Z por ação.

### T6.2 · Propriedades dos nós, com animação (guia 13)

**Objetivo:** ajustar e animar qualquer parâmetro de um nó.

**Faz:** clicar no nó mostra seus parâmetros no painel Params, com keyframes na timeline e curvas; duplo clique abre as propriedades; os efeitos importados do Harmony trazem a animação.

**Antes de começar:** os parâmetros passam a ficar em uma camada `lullaby_` nova dentro do grafo. Versões antigas do Lullaby não leem os efeitos animados. Aprovado pelo estúdio em 2026-12-08.

**Aceite:** um Blur e uma Transparency animados batem com os keyframes; as cenas atuais renderizam igual.

### T6.3 · Seleção ligada ao palco (guia 13)

**Objetivo:** achar e mover as peças do rig sem procurar na rede.

**Faz:** clicar no desenho no palco seleciona e mostra o nó; mover e girar vários Pegs juntos; atalhos para pai, filho e irmãos, com opção de pular efeitos; nó Selection Lock, para peças que não podem ser clicadas no palco.

**Aceite:** animar um braço inteiro clicando só no palco e usando os atalhos de pai e filho, em um rig importado com mais de 100 nós.

### T6.4 · Grupos e organização da rede (guia 13)

**Objetivo:** manter legível um rig com centenas de nós.

**Faz:** ligar fios nas portas do grupo fechado; dar nome às portas; criar, editar e mover backdrops com o conteúdo; cor por nó; miniatura do desenho; pontos de dobra nos fios; nós favoritos na inserção rápida.

**Antes de começar:** conferir se cor, nome de porta e ponto de dobra cabem em atributos opcionais do `graph_xml`.

**Aceite:** organizar o rig do Portão 5 em grupos com portas nomeadas e backdrops, sem entrar nos grupos para ligar fios.

### T6.5 · Mesclagem, máscaras e visibilidade (guias 13 e 16)

**Objetivo:** compor luz, sombra e recortes dentro da rede.

**Faz:** nó Blending (Multiply, Screen, Add, Overlay e os outros modos do motor); Visibility funcionando (hoje importa e não faz nada); Matte Blur e Matte Resize; seletor de camada de arte que separa linha e cor em qualquer ponto; filtro de porta, que deixa passar ou tira partes da imagem pelo nome.

**Aceite:** uma sombra em Multiply com máscara suave sobre o personagem, igual no preview e no render final.

### T6.6 · Biblioteca de efeitos (guia 16)

**Objetivo:** cobrir os efeitos 2D usados no dia a dia.

**Faz:** blur direcional, radial e de zoom; matiz e saturação, brilho e contraste, curvas e níveis; gradiente, grão, ruído e turbulência; Colour-Override com editor de paleta; luz sobre desenho 2D (volume e Light Shading).

**Aceite:** cada efeito tem teste de render determinístico e todos os parâmetros animáveis.

### T6.7 · Nós de transformação (guia 4)

**Objetivo:** dar ao rigger as restrições e automações do Harmony.

**Faz:** Constraint de um, dois e vários pontos; Static Transformation; Transformation Limit; Transformation Switch e Gate; Quadmap; Dynamic Spring, para cabelo e orelha com inércia.

**Aceite:** uma mecha segue a cabeça com mola e renderiza igual em qualquer ordem de quadros; a mão segura um objeto e o solta no meio da cena.

### T6.8 · Deformadores completos (guia 1)

**Objetivo:** ter os deformadores que os rigs do Harmony usam.

**Faz:** osso, envelope, Free Form e Weighted Deform; troca de cadeia por pose (Deformation Switch); saída cinemática em qualquer ponto da curva; bitmap também dobra; alças exatas com dois deformadores em sequência.

**Antes de começar:** avaliar um deformador único no estilo Shape-Aware (pontos, ossos e gaiola) em vez de um nó por tipo.

**Aceite:** os rigs importados com Weighted Deform abrem sem aviso; um rosto vira de três quartos com envelope, com linhas nítidas.

### T6.9 · Controles dentro do rig (guia 2)

**Objetivo:** controlar várias peças com um slider ou joystick na tela.

**Faz:** nó de controle com slider, grade ou joystick; aprende as poses a partir dos keyframes da timeline; soma ajustes sem apagar a animação, como o Attribute Controller do Harmony 27; importa o que for possível do Master Controller.

**Aprovado pelo estúdio em 2026-12-10.** Os controles ficam em camadas ou valores novos com o prefixo `lullaby_`, sem mudar o que já existe. Uma cena sem controles abre no Synfig como antes.

**Aceite:** virar a cabeça com um joystick, ajustar a boca por cima e manter as duas coisas.

### T6.10 · Saídas, cache e desempenho (guia 13)

**Objetivo:** trabalhar fluido em cenas com vários personagens.

**Faz:** vários Displays, com troca na área de trabalho; nós Write que renderizam passes separados; cache por Composite no preview, sem mudar o render final; modo que mostra o tempo de cada nó.

**Aceite:** dois personagens importados tocam a 24 fps no preview, e um comando renderiza personagem e sombra em sequências separadas.

### T6.11 · Tinta ligada às linhas (guias 10 e 11)

**Objetivo:** editar uma linha depois de pintar e a cor acompanhar, como no Harmony, onde a linha e a cor dividem a mesma borda.

**Antes de começar:** ver se os vínculos que o `.sif` já tem bastam. Se for preciso guardar algo novo na cena, pedir aprovação.

**Faz:** a área pintada pelo balde fica ligada às linhas que a fecham; mover pontos, animar ou trocar a forma das linhas atualiza a cor; se a área abrir, a última forma fica e o programa avisa; um comando desliga a tinta da linha. As pinturas antigas continuam como estão.

**Aceite:** pintar um rosto feito com várias linhas, animar o queixo com keyframes e a cor acompanhar sem frestas no preview e no render final; desfazer funciona; o custo por quadro cabe na regra 11.

**Portão 6:** refazer do zero um braço completo do Combinho, espelhar para o outro lado, controlar com um joystick e aplicar um blur animado, em tempo igual ou menor que no Harmony.

## Fase 7: Desenho e animação do dia a dia

Estas tarefas vieram da comparação do Lullaby com o manual do Harmony Premium (2.734 funções, 2026-12-08). São as faltas fora do plano que mais pesam no trabalho diário. O estúdio aprovou a fase em 2026-12-08 e adiantou T7.1, T7.2 e T7.3 para logo depois da T6.4.

### T7.1 · Borracha e cortador vetoriais (guia 10)

**Objetivo:** corrigir um desenho vetorial apagando e cortando, sem editar ponto por ponto.

**Faz:** borracha que apaga pedaços de linha e de cor e mantém o resto vetorial; cortador por laço ou retângulo, para mover, copiar ou apagar a parte escolhida; tirar sobras de linha num cruzamento; opção de agir só na camada de arte atual ou em todas.

**Aceite:** apagar o meio de uma linha com espessura variável e cortar metade de uma área pintada, sem mudar o que sobrou; um Ctrl+Z por ação.

### T7.2 · Painel de troca de desenhos (guia 13)

**Objetivo:** trocar boca, mão e olho com um clique, como no Drawing Substitutions.

**Faz:** painel com miniaturas dos desenhos da peça selecionada; clicar troca o desenho no quadro atual; teclas para anterior e próximo; criar, duplicar e renomear desenhos. As miniaturas têm limite de memória.

**Aceite:** fazer dez trocas de boca e de mão num rig importado, usando só o palco e o painel; a timeline e o Xsheet mostram as trocas.

### T7.3 · Pivô por desenho (guia 13)

**Objetivo:** cada desenho de uma peça girar pelo próprio ponto, como uma mão aberta e uma fechada.

**Antes de começar:** definir onde o pivô fica guardado. Se a cena precisar guardar algo novo, pedir aprovação do estúdio.

**Faz:** ferramenta para mover o pivô do desenho atual; opção de usar o pivô no desenho ou no Peg; importar os pivôs do Harmony.

**Aceite:** duas mãos com pivôs diferentes giram certo na mesma animação; as cenas atuais renderizam igual.

### T7.4 · Mesa de luz (guia 8)

**Objetivo:** desenhar vendo as outras peças e camadas de arte esmaecidas.

**Faz:** mostrar as outras camadas com opacidade ajustável; mesa de luz entre Line, Color, Overlay e Underlay; funciona junto com o onion skin e não aparece no render final.

**Aceite:** limpar um rascunho em outra camada com a mesa de luz ligada; o render final não muda.

### T7.5 · Guias de desenho (guia 10)

**Objetivo:** desenhar em perspectiva e simetria com o traço preso às guias.

**Faz:** guias de um, dois e três pontos de fuga, isométrica, paralela e elipse; simetria; o traço se encaixa na guia; guias salvas para reusar.

**Antes de começar:** definir onde as guias ficam guardadas. Se a cena precisar guardar algo novo, pedir aprovação do estúdio.

**Aceite:** desenhar uma sala em dois pontos de fuga e um rosto com simetria; as guias não saem no render.

### T7.6 · Colar especial e ciclos (guias 5 e 7)

**Objetivo:** reusar animação sem refazer keyframes.

**Faz:** colar só posição, rotação, escala, desenho ou deformação; colar invertido ou somado à pose atual; repetir um trecho como ciclo, com opção de ida e volta.

**Aceite:** transformar um passo em uma caminhada de oito passos e copiar só a troca de desenhos de uma mão para a outra.

### T7.7 · Morphing entre desenhos (guia 10)

**Objetivo:** gerar os intermediários entre dois desenhos vetoriais.

**Antes de começar:** definir como as dicas ficam guardadas. Se a cena precisar guardar algo novo, pedir aprovação do estúdio.

**Faz:** ligar dois desenhos-chave; dicas que dizem qual ponto vira qual; ajuste de velocidade; transformar os intermediários em desenhos editáveis.

**Aceite:** uma mecha e uma mancha de cor passam de uma forma a outra em doze quadros, sem cruzar linhas, e renderizam igual em qualquer ordem de quadros.

### T7.8 · Pintura avançada (guias 10 e 11)

**Objetivo:** pintar muitos desenhos com poucos cliques.

**Faz:** pintar por laço; pintar só o que está vazio; repintar uma cor e despintar; pintar vários desenhos da peça de uma vez; fechar frestas ao pintar; mostrar áreas sem tinta.

**Aceite:** pintar e repintar doze desenhos de uma mão em menos de um minuto.

**Portão 7:** o estúdio faz uma cena de cut-out e uma de quadro a quadro, do desenho ao render, só no Lullaby.

## Fase 8: Completar o que está em parte

Pedido do estúdio em 2026-12-08: antes de abrir funções novas, deixar completas as 779 que o Lullaby tem só em parte. São 30 tarefas: 15 novas e 15 que já estavam nas fases 3, 6 e 7. **Esta é a ordem de execução a partir da T6.4.** A lista de itens de cada tarefa está em [harmony-parcial.md](harmony-parcial.md).

**Regras da fase:**

- Cada tarefa começa conferindo os itens no programa e termina com todos marcados no checklist. O que for grande demais para um PR vira mais de um.
- As 15 tarefas antigas mantêm o próprio objetivo e aceite, e somam os itens do checklist.
- Se um item pedir mudança no formato da cena, pedir aprovação do estúdio antes. T3.2 e T6.9 foram aprovadas em 2026-12-10. Na T8.2, os marcadores de cena guardam cor, duração e nota em atributos `lullaby_` do `<keyframe>` (o Synfig 1.4 ignora atributos que não conhece): aprovado em 2026-12-11. Também na T8.2, o ease de entrada e de saída separados usa um atributo `lullaby_` do waypoint: aprovado em 2026-12-12. O estúdio pediu também expressões em texto (valor `lullaby_expression`) e o nó de Retime no grafo em 2026-12-12; o Synfig 1.4 não lê esses recursos, e cenas sem eles continuam iguais.
- Se um item não fizer sentido no Lullaby, perguntar ao estúdio antes de tirar da lista.
- A T7.8 parte da T5.7. A T6.11 não tem itens em parte e fica para depois desta fase.

| Ordem | Tarefa | Nome | Itens |
| --- | --- | --- | --- |
| 1 | T7.1 | Borracha e cortador vetoriais | 3 |
| 2 | T7.2 | Painel de troca de desenhos | 8 |
| 3 | T7.3 | Pivô por desenho | 4 |
| 4 | T8.1 | Xsheet e exposições | 56 |
| 5 | T8.2 | Timeline, keyframes e curvas | 62 |
| 6 | T8.3 | Transformar, selecionar e fazer breakdown | 41 |
| 7 | T7.6 | Colar especial e ciclos | 8 |
| 8 | T8.4 | Node View e camadas | 54 |
| 9 | T6.5 | Mesclagem, máscaras e visibilidade | 17 |
| 10 | T6.6 | Biblioteca de efeitos | 47 |
| 11 | T6.7 | Nós de transformação | 17 |
| 12 | T6.8 | Deformadores completos | 24 |
| 13 | T8.15 | IK e esqueleto | 8 |
| 14 | T6.9 | Controles dentro do rig | 20 |
| 15 | T6.10 | Saídas, cache e desempenho | 14 |
| 16 | T8.6 | Pincel e lápis | 46 |
| 17 | T8.7 | Ferramentas de linha e forma | 25 |
| 18 | T8.5 | Cor e paletas | 43 |
| 19 | T7.8 | Pintura avançada | 10 |
| 20 | T7.4 | Mesa de luz e camadas de arte | 6 |
| 21 | T8.8 | Vista, onion skin e Shift & Trace | 38 |
| 22 | T7.5 | Guias de desenho | 13 |
| 23 | T7.7 | Morphing entre desenhos | 7 |
| 24 | T3.2 | Câmera no core | 19 |
| 25 | T8.11 | Partículas em nós | 28 |
| 26 | T8.10 | Som e lip-sync | 13 |
| 27 | T8.9 | Biblioteca, símbolos e skins | 26 |
| 28 | T8.12 | Importar e vetorizar | 30 |
| 29 | T8.13 | Exportar, render e jogos | 31 |
| 30 | T8.14 | Interface, preferências, atalhos e scripts | 61 |

### T8.1 · Xsheet e exposições

**Faz:** inserir, puxar e sobrescrever células; preencher em sequência, ciclo ou aleatório; colunas sincronizadas; tipos, cores e filtros de coluna; exposições-chave.

**Aceite:** refazer a Xsheet de uma cena de 100 quadros só pelo painel, com um Ctrl+Z por ação.

### T8.2 · Timeline, keyframes e curvas

**Faz:** inserir e tirar quadros em todas as camadas; marcadores com cor e duração; presets de ease em lote; keyframe em todos os parâmetros; curvas com filtro, velocidade e passo; deslocar uma animação inteira.

**Aceite:** trocar o ritmo de uma animação de 5 segundos sem abrir waypoint por waypoint.

### T8.3 · Transformar, selecionar e fazer breakdown

**Faz:** clique que pega só Pegs; laço; inclinar, espelhar e empurrar por tecla; travar e destravar em massa; mover Pegs e controles de deformação juntos; painel de breakdown com botões.

**Aceite:** posar e fazer os breakdowns de um rig importado só com o palco, a timeline e o painel de breakdown.

### T8.4 · Node View e camadas

**Faz:** pontos de dobra que dividem fios; miniaturas por nó; categorias e histórico de nós; copiar e apagar backdrops; mover nós entre grupos; atalhos de ligação; notas.

**Aceite:** montar um rig de 30 nós pelo teclado e pelo mouse, com os atalhos do Harmony.

### T8.5 · Cor e paletas

**Faz:** paletas com nome, ordem, clone e vínculo a arquivo; amostras com gradiente; roda de cor; achar cores repetidas ou sem uso; espaço de cor da cena.

**Aceite:** trocar um personagem de dia para noite por paleta clonada, sem repintar.

### T8.6 · Pincel e lápis

**Faz:** estabilizador; curva de pressão; presets e pontas salvos no programa; forma, ângulo, inclinação e papel na linha texturizada; retoque de espessura.

**Aceite:** criar, salvar e reusar um lápis e um pincel próprios, com caneta, em vetor e em bitmap.

### T8.7 · Ferramentas de linha e forma

**Faz:** linha reta, curva e em S; elipse; encaixe no contorno; caixa de controle nos pontos; perspectiva que altera o traço; ordem dos traços; texto completo.

**Aceite:** desenhar e corrigir um objeto só com as ferramentas de linha e forma.

### T8.8 · Vista, onion skin e Shift & Trace

**Faz:** escolher desenhos do onion skin na timeline e no palco; Shift & Trace com escala e clique; girar a vista por tecla; área segura, grades de campos, folhear desenhos e tela cheia.

**Aceite:** fazer os intermediários de uma virada de cabeça só com onion skin e Shift & Trace.

### T8.9 · Biblioteca, símbolos e skins

**Faz:** painel de biblioteca com pastas, miniaturas e prévia; símbolos que abrem e fecham; skins por grupo.

**Aceite:** arrastar um personagem da biblioteca para uma cena nova e trocar a roupa pela skin.

### T8.10 · Som e lip-sync

**Faz:** cortar, mover e dar fade no som; forma de onda na timeline e na Xsheet; som ao arrastar o quadro; prévia das bocas.

**Aceite:** sincronizar uma fala de 10 segundos, com dois trechos de som, sem sair do Lullaby.

### T8.11 · Partículas em nós

**Faz:** emissor, regiões, forças e visualização como nós, sobre a camada `lullaby_particles`; tamanho e cor por idade. O mesmo quadro sai igual em qualquer ordem.

**Aceite:** montar chuva e fumaça na Node View, com render idêntico quadro a quadro ou em blocos.

### T8.12 · Importar e vetorizar

**Faz:** alinhamento ao importar; sequências; PSD em camadas; vídeo com áudio; bitmap editável; presets e fila do vetorizador.

**Aceite:** importar um PSD, um vídeo e uma sequência de rascunhos e vetorizar a sequência de uma vez.

### T8.13 · Exportar, render e jogos

**Faz:** presets de vídeo, ProRes, vídeo com alfa e GIF; mais formatos e 16 bits; envio à farm pelo programa; player; sprite sheet com várias resoluções, paletas e clipes.

**Aceite:** exportar a mesma cena em H.264, ProRes 4444 e sprite sheet sem parâmetros manuais.

### T8.14 · Interface, preferências, atalhos e scripts

**Faz:** busca e conjuntos de atalhos, com um conjunto Harmony; preferências, qualidade da prévia e autosave completos; editor e botões de script; boas-vindas; opções do instalador.

**Aceite:** quem vem do Harmony trabalha um dia com o conjunto de atalhos Harmony.

### T8.15 · IK e esqueleto

**Faz:** IK em cadeia longa; limites de ângulo; prender qualquer peça; ligar ossos ao rig em lote; modo de montagem do esqueleto.

**Aceite:** andar um personagem com os pés presos, sem o joelho dobrar ao contrário.

### T8.16 · Novidades da versão

**Faz:** janela "Novidades" que abre na primeira execução de cada versão nova (e na primeira instalação), com a lista de mudanças e a caixa "Não mostrar de novo"; o mesmo conteúdo no menu Ajuda; texto vindo de um `CHANGELOG` do repositório, em português e inglês, empacotado nos três sistemas; a última versão vista fica nas preferências. Segue o que o Harmony faz.

**Aceite:** atualizar de uma versão para outra abre a janela uma vez só; o menu Ajuda abre sempre; um teste falha se faltar seção para a versão atual.

**Portão 8:** o estúdio confere no Mac uma amostra de cada tarefa.

## Versões 1.0 e 2.0

Decidido com o estúdio em 2026-12-10.

- **1.0, alvo 2027-03-10:** o Lullaby para animar no dia a dia, testado em produção real. Não precisa ter tudo o que o Harmony tem.
- **2.0:** o Lullaby pau a pau com o Harmony: todas as tarefas da fase 8, mais o que o Lullaby ainda não tem de jeito nenhum.
- **3.0:** rig mais fácil que o do Harmony (fase 12).

**Escopo da 1.0**, na ordem da fase 8:

| Mês | Tarefas |
| --- | --- |
| 1 | T8.2, T8.3, T7.6, T8.4, T6.5, T6.6, T6.7, T6.8 |
| 2 | T8.6 (pincéis com libmypaint), T8.5, T8.8, T8.10, T8.12, T8.13; T6.10, T8.7 e T7.4 se couber |
| 3 | Sem funções novas: curta-piloto com a equipe, correção de bugs, desempenho em cenas grandes, instaladores dos três sistemas, manual básico (parte da fase 10) |

**Aceite da 1.0:** um curta-piloto feito inteiro no Lullaby; nenhum travamento conhecido sem correção; instaladores testados no CI nos três sistemas; benchmark sem piora em relação à versão anterior.

**Fica para depois da 1.0:** T8.15, T6.9, T7.8, T7.5, T7.7, T3.2, T8.11, T8.9, T8.14, T6.11, e as fases 9 (interface nova), 10 (manual completo) e 11 (ilustração). Android e iPad só depois da 2.0, e antes disso decidir entre Qt e GTK 4 (ver fase 9). Para o iPad, consultar um advogado sobre GPL e App Store.

**Antes de lançar a 1.0:** decidir se o instalador do macOS será assinado (conta de desenvolvedor Apple).

## Fase 9: Interface em GTK 4

Decidido com o estúdio em 2026-12-10. O GTK 3 está no fim da vida. Migrar para o GTK 4 custa muito menos que ir para o Qt: a linguagem continua C++, e o motor (`synfig-core`) não depende do GTK. A migração é feita aos poucos, sem parar a fase 8.

O que o GTK 4 tira e o Lullaby usa hoje (medido em 2026-12-10, em cerca de 185 mil linhas de interface): cerca de 150 usos de `Gtk::Menu` e `Gtk::MenuItem`, `UIManager` e `Gtk::Action` em 29 arquivos (o menu principal inteiro), 37 diálogos com `run()`, e eventos de mouse e teclado no estilo antigo em pelo menos 15 arquivos.

**Regra desde a T8.2:** código novo de interface usa o que o GTK 3.24 e o GTK 4 aceitam: diálogos sem `run()` (resposta por sinal), controladores de evento (`Gtk::GestureMultiPress`, `Gtk::EventControllerKey`, `Gtk::EventControllerMotion`) quando o GTK 3.24 tiver o equivalente, menus por `Gio::Menu` com ações `Gio::SimpleAction`. Onde o GTK 3 não tiver equivalente, o código antigo fica isolado numa função pequena.

### T9.1 · Ações e menus em Gio
Trocar `UIManager`, `Gtk::Action` e `Gtk::ActionGroup` por `Gio::SimpleAction` e `Gio::Menu`, que já existem no GTK 3. Atalhos continuam os mesmos e editáveis.
Aceite: todos os menus e atalhos funcionam como antes; nenhum uso de `UIManager`.

### T9.2 · Menus de contexto em Gio
Trocar `Gtk::Menu` e `Gtk::MenuItem` por `Gio::Menu` com `Gtk::Menu` construído do modelo (no GTK 4 vira `Gtk::PopoverMenu`).
Aceite: nenhum `Gtk::MenuItem` criado à mão.

### T9.3 · Diálogos sem run()
Cada diálogo responde por sinal.
Aceite: nenhum `run()` na interface.

### T9.4 · Eventos de mouse e teclado
Painéis e ferramentas passam para controladores de evento. A tela de desenho e a pressão da mesa digitalizadora são testadas em Linux, Windows e macOS.
Aceite: as ferramentas de desenho mantêm a pressão; os testes de interface passam.

### T9.5 · Troca para gtkmm 4
**Antes de começar:** aprovação do estúdio. Medir memória e velocidade numa máquina de 4 GB sem placa de vídeo boa (o GTK 4 desenha pela CPU quando não tem GPU) e comparar com o GTK 3.
Contêineres, arrastar e soltar, janelas internas e o tema escuro passam para o GTK 4. Os instaladores dos três sistemas são refeitos.
Aceite: compila e passa nos testes nos três sistemas; benchmark sem piora acima de 10%; sem perda de função em relação ao GTK 3.

## Fase 10: Manual do Lullaby

Pedido do estúdio em 2026-12-10. Começa depois da fase 8, quando as ferramentas param de mudar.

### T10.1 · Site do manual no GitHub Pages
Site gerado a partir de `docs/manual/` (MkDocs Material ou Docusaurus, escolher no começo da tarefa), com busca, menu lateral, modo escuro e a marca do Lullaby. Publicação automática a cada versão, por GitHub Actions.
Aceite: o site abre em `pattchvs.github.io/lullaby`, em português e inglês, e se atualiza sozinho.

### T10.2 · Conteúdo do manual
Uma página por ferramenta e painel, com texto próprio e capturas do Lullaby. Ponto de partida: `docs/harmony-parcial.md` e `docs/progress/`.
**Nunca copiar texto, imagens ou estrutura do manual do Harmony**: ele é protegido. Citar nomes de funções do Harmony é permitido.
Aceite: todas as ferramentas da fase 8 documentadas nos dois idiomas.

### T10.3 · Vindo do Harmony
Tabela de cada função do Harmony e onde ela fica no Lullaby, com atalhos equivalentes e um guia para abrir os arquivos do Harmony.
Aceite: um usuário do Harmony acha cada função pelo nome que já conhece.

## Fase 12: Rig fácil (versão 3.0)

Pedido do estúdio em 2026-12-10, guardado para a 3.0. Ainda não tem tarefas fechadas: começa por um estudo.

**Objetivo:** montar um personagem no Lullaby deve levar bem menos tempo e passos que no Harmony.

**Onde o rig do Harmony mais pesa:** nós ligados à mão na Node View; pivôs colocados um a um; cutters à mão em cada junta; master controllers só com JavaScript; cada ângulo do turnaround quase um rig novo; mudar o rig quebra cenas já animadas; deformers sem pintura de peso.

**Primeiro passo (estudo):** gravar o riggeiro do estúdio montando um personagem e medir o tempo de cada etapa. As ideias abaixo são escolhidas pelo que mais pesa nessa medição. O estudo e o ganho medido podem entrar no TCC.

**Ideias a avaliar:**
- Rig automático pelas camadas: hierarquia montada pelos nomes das partes e pivô no meio da sobreposição entre duas partes.
- Moldes de esqueleto (bípede, quadrúpede) arrastados sobre o desenho.
- Juntas sem emenda automáticas, sem cutter manual.
- Rig direto na tela; a Node View fica para casos avançados.
- Controles sem programar: gravar pose A e pose B e gerar um slider, com troca de desenhos (base: T6.9).
- Turnaround como poses do mesmo rig, com slider de ângulo.
- Pesos pintados nos ossos (o Synfig já tem ossos com peso).
- Verificador de rig: pivô fora do lugar, desenho faltando, parte sem pai.
- Rig com versão: mudar o rig sem quebrar cenas, e reaproveitar animação entre personagens com o mesmo esqueleto.
- Separar partes de um desenho chapado por IA, opcional (regra dos computadores fracos).

## Modelos e limites do plano Pro

O Sonnet faz a maior parte do trabalho. O Opus entra só onde a decisão é cara de errar: arquitetura do core, desempenho e revisão nos portões. Isso deixa o plano Pro durar a semana inteira.

**Como o plano Pro mede o uso:**

- Há um limite por sessão, que reinicia a cada 5 horas, e um limite semanal que vale para todos os modelos.
- O uso do claude.ai, do Claude Code e do Claude Desktop sai do mesmo limite. Conversas no chat durante uma sessão de código gastam a mesma cota.
- A Anthropic não publica quanto cabe em cada sessão: depende do tamanho da conversa, do modelo e do nível de esforço. Por isso os números de sessões abaixo são estimativas, para calibrar no sprint 1 pelo `/status`.
- O Opus gasta bem mais cota que o Sonnet. A própria Anthropic recomenda o Sonnet para a grande maioria do trabalho de código.
- Desde a versão 2.1.280 do Claude Code, o modelo padrão no Pro é o Opus 5.5. Por isso o padrão deve ser trocado para Sonnet (protocolo abaixo).

**Três modos de trabalho:**

| Modo | Comando | Usa | Quando |
| --- | --- | --- | --- |
| S | `/model sonnet` | Sonnet do início ao fim | Plugins Python, infraestrutura, testes, painéis simples |
| P | `/model opusplan` | Opus no plan mode, Sonnet na execução | C++ com desenho difícil: o Opus planeja, o Sonnet escreve o código |
| O | `/model opus` | Opus do início ao fim | Estudos, análise de desempenho, desenho de API e revisões de portão |

**Quem faz cada tarefa:**

| Tarefa | Modo | Sessões (estimativa) | Por quê |
| --- | --- | --- | --- |
| T0.1 Fork, build e CI | S | 2 | Trabalho conhecido, muita tentativa e erro de compilação |
| T0.2 Rebrand | S | 2 | Troca de textos e ícones em muitos arquivos |
| T0.3 Benchmark | S | 2 | Scripts e um executável pequeno |
| T0.4 Biblioteca lullaby\_sif | S | 3 | Python com testes, escopo claro |
| T0.5 Git LFS, render e Flamenco | S | 2 | Scripts e configuração |
| T1.1 a T1.7, T1.9, T1.10 Plugins | S | 1 cada, 2 na T1.5 | Python sobre a biblioteca, critério de aceite claro |
| T1.8 Importar .xstage | P | 2 | Mapear o formato do Harmony pede um plano antes |
| T2.1 Desempenho | O, depois S | 1 + 2 | O Opus analisa o perfil e escolhe os gargalos; o Sonnet corrige |
| T2.2 Conversor de IK | P | 3 | Matemática e integração com ossos e conversores |
| T2.3 Painel Xsheet | P | 3 | GTK e sistema de ações do desfazer |
| T2.4 Python embutido | O, depois P | 1 + 4 | A API vai durar anos: o desenho fica com o Opus |
| T2.5 Onion skin e Shift & Trace | P | 3 | Renderizador da área de trabalho |
| T2.6 Painel de grafo | S | 2 | Construído sobre a API da T2.4 |
| T3.1 Camada raster | P | 4 | Formato .sfg, Brush Tool e onion skin |
| T3.2 Câmera no core | O, depois P | 1 + 4 | Muda o formato e o render |
| T3.3 Curve Deformer | P | 3 | Geometria no motor Cobra |
| T3.4 Partículas | P | 3 | Render determinístico |
| T3.5 Linha texturizada | P | 3 | Render por carimbo |
| T3.6 Estudo de GPU | O, depois P | 1 + 2 | Estudo e protótipo |
| T6.1 Edição rápida de nós | P | 3 | Muitas ações pequenas, todas com desfazer |
| T6.2 Propriedades dos nós, com animação | O, depois P | 1 + 3 | Muda o que a cena guarda |
| T6.3 Seleção ligada ao palco | P | 2 | Seleção entre painéis e área de trabalho |
| T6.4 Grupos e organização da rede | P | 3 | Interface extensa, formato já existente em parte |
| T6.5 Mesclagem, máscaras e visibilidade | P | 2 | Motor Cobra |
| T6.6 Biblioteca de efeitos | S | 4 | Muitos efeitos pequenos e parecidos |
| T6.7 Nós de transformação | P | 3 | Matemática de transformação e ordem de avaliação |
| T6.8 Deformadores completos | O, depois P | 1 + 5 | Geometria difícil, várias sessões |
| T6.9 Controles dentro do rig | O, depois P | 1 + 3 | A forma do controle vai durar anos |
| T6.10 Saídas, cache e desempenho | P | 3 | Cache no preview e render em lote |
| T6.11 Tinta ligada às linhas | O, depois P | 1 + 2 | Pode mudar o que a cena guarda |
| T7.1 Borracha e cortador vetoriais | P | 3 | Geometria de linhas com espessura |
| T7.2 Painel de troca de desenhos | P | 2 | Painel novo sobre o Switch que já existe |
| T7.3 Pivô por desenho | O, depois P | 1 + 1 | Pode mudar o que a cena guarda |
| T7.4 Mesa de luz | P | 2 | Renderizador da área de trabalho |
| T7.5 Guias de desenho | P | 3 | Encaixe do traço e alças na tela |
| T7.6 Colar especial e ciclos | P | 2 | Muitas ações, todas com desfazer |
| T7.7 Morphing entre desenhos | O, depois P | 1 + 3 | Correspondência entre formas |
| T7.8 Pintura avançada | P | 2 | Construída sobre a T5.7 |
| T8.1 Xsheet e exposições | P | 3 | Muitos itens pequenos na mesma área |
| T8.2 Timeline, keyframes e curvas | P | 4 | Muitos itens pequenos na mesma área |
| T8.3 Transformar, selecionar e fazer breakdown | P | 3 | Muitos itens pequenos na mesma área |
| T8.4 Node View e camadas | P | 3 | Muitos itens pequenos na mesma área |
| T8.5 Cor e paletas | O, depois P | 1 + 3 | Pode mudar o que a cena guarda |
| T8.6 Pincel e lápis | P | 4 | Muitos itens pequenos na mesma área |
| T8.7 Ferramentas de linha e forma | P | 3 | Muitos itens pequenos na mesma área |
| T8.8 Vista, onion skin e Shift & Trace | P | 3 | Muitos itens pequenos na mesma área |
| T8.9 Biblioteca, símbolos e skins | P | 3 | Muitos itens pequenos na mesma área |
| T8.10 Som e lip-sync | P | 3 | Muitos itens pequenos na mesma área |
| T8.11 Partículas em nós | P | 3 | Muitos itens pequenos na mesma área |
| T8.12 Importar e vetorizar | P | 3 | Muitos itens pequenos na mesma área |
| T8.13 Exportar, render e jogos | S | 3 | Muitos itens pequenos na mesma área |
| T8.14 Interface, preferências, atalhos e scripts | S | 4 | Muitos itens pequenos na mesma área |
| T8.15 IK e esqueleto | O, depois P | 1 + 3 | Matemática e ordem de avaliação |
| T8.16 Novidades da versão | S | 1 | Janela simples e um arquivo de texto |
| Revisão de cada portão | O | 1 por portão | Ler os PRs da fase com olhos novos |

O Haiku pode cuidar de tarefas mecânicas dentro das sessões S (trocar strings no rebrand, traduzir textos de interface), pelo `/model haiku`. O Fable não entra no plano: no Pro ele é pago com créditos de uso à parte.

## Sprints

São 15 sprints de uma semana, cada um com 5 sessões de até 5 horas (uma por dia útil), cerca de 4 meses de trabalho do Claude Code sem contar as pausas dos portões. As três regras abaixo existem para a cota semanal chegar ao fim da semana.

**Regras dos sprints:**

1. **Uma sessão por janela de 5 horas, no máximo 5 por semana.** É o ponto de partida. Se no sprint 1 o `/status` mostrar mais de 80% da cota semanal gasta antes de sexta, os sprints seguintes passam a 4 sessões e o calendário se estica.
2. **No máximo uma sessão no modo O por sprint.** É o modo que mais gasta. Por isso estudos e revisões nunca caem no mesmo sprint.
3. **Folga planejada.** Alguns sprints têm uma sessão livre, para corrigir o que atrasou. Se nada atrasou, a folga vira a próxima tarefa da fila.

| Sprint | Sessões (modo) | Entrega |
| --- | --- | --- |
| 1 | T0.1 (S, 2) · T0.2 (S, 2) · T0.4 início (S, 1) | Lullaby compilando com a marca nova; calibração da cota |
| 2 | T0.4 (S, 2) · T0.3 (S, 2) · T0.5 início (S, 1) | Biblioteca de plugins e benchmark na CI |
| 3 | T0.5 (S, 1) · revisão do portão 0 (O, 1) · T1.1, T1.2, T1.3 (S, 1 cada) | Farm funcionando; paleta, lip sync e câmera |
| 4 | T1.4 (S, 1) · T1.5 (S, 2) · T1.6 (S, 1) · T1.7 (S, 1) | Xsheet por CSV, controles, breakdown, troca de pai |
| 5 | T1.8 (P, 2) · T1.9 (S, 1) · T1.10 (S, 1) · folga (1) | Fase 1 completa; o estúdio começa o curta-piloto |
| 6 | Correções pedidas pelo piloto (S, 4) · revisão do portão 1 (O, 1) | Portão 1 fechado; ordem da fase 2 revista |
| 7 | T2.1 análise (O, 1) e correções (S, 2) · T2.2 início (P, 2) | Área de trabalho mais rápida |
| 8 | T2.2 (P, 1) · T2.3 (P, 3) · folga (1) | IK e painel Xsheet |
| 9 | T2.4 desenho da API (O, 1) e implementação (P, 4) | Python embutido, Breakdown ao vivo |
| 10 | T2.5 (P, 3) · T2.6 (S, 2) | Onion skin, Shift & Trace e painel de grafo |
| 11 | Revisão do portão 2 (O, 1) · T3.1 (P, 4) | Portão 2 fechado; camada raster |
| 12 | T3.2 desenho (O, 1) e implementação (P, 4) | Câmera no core |
| 13 | T3.3 (P, 3) · T3.4 início (P, 2) | Curve Deformer |
| 14 | T3.4 (P, 1) · T3.5 (P, 3) · folga (1) | Partículas e linha texturizada |
| 15 | T3.6 estudo (O, 1) e protótipo (P, 2) · folga (2) | Relatório de GPU; Lullaby pronto para a série |

Entre o sprint 5 e o 6 o Claude Code fica parado enquanto o estúdio faz o curta-piloto. Essa pausa não gasta cota.

## Protocolo de cada sessão

O que mais gasta cota é sessão longa e misturada, porque cada mensagem reenvia toda a conversa anterior. O protocolo abaixo mantém cada sessão curta e focada numa tarefa só.

**Uma vez, antes do sprint 1:**

1. Deixar o Sonnet como padrão no arquivo `~/.claude/settings.json`:

```json
{
  "model": "sonnet"
}
```

2. Entrar no Claude Code só com a conta do plano. Não definir a variável `ANTHROPIC_API_KEY`: com ela, o Claude Code cobra pela API em vez do plano.
3. Deixar os créditos de uso desligados, para nada ser cobrado além dos R$ 99 sem decisão consciente.
4. Acrescentar ao CLAUDE.md o bloco do fim desta seção.

**Em cada sessão:**

1. **Começar limpo:** `/clear`, depois o modelo do modo da sessão (`/model sonnet`, `/model opusplan` ou `/model opus`).
2. **Ler o recado da sessão anterior:** "Leia docs/PLAN.md e docs/progress/T2.2.md e continue a tarefa T2.2." Isso substitui o histórico longo.
3. **Planejar antes de mexer em mais de 2 ou 3 arquivos:** pedir o plano primeiro e aprovar antes de o código ser escrito.
4. **Esforço médio:** é o padrão do Sonnet 5.5 e do Opus 5.5. `/effort high` só nas sessões O.
5. **Olhar o consumo:** `/status` mostra o que resta. `/context` mostra o que está carregado na conversa. Se a conversa crescer muito numa tarefa longa, `/compact`.
6. **Fechar com folga:** perto de 80% da cota da janela, pedir: "Pare aqui, faça commit do que está pronto e escreva docs/progress/\<tarefa>.md com o que falta." No Pro, o Claude Code só pode terminar o passo em andamento depois de atingir o limite uma vez por semana. Não conte com isso.
7. **Não usar o chat do claude.ai durante a sessão de código**, porque ele gasta da mesma cota.

**Acréscimo ao CLAUDE.md:**

```markdown
## Sessions and usage (Pro plan)
- One task per session. At the start, read docs/PLAN.md and docs/progress/<task>.md if it exists.
- Default model is Sonnet. The user switches to opusplan or opus when the task's mode in PLAN.md says so; do not ask to switch.
- Plan before editing more than 2-3 files, and wait for approval.
- Keep context small: read only the files the task needs; prefer grep and targeted reads over loading whole folders.
- When the user says the session is ending, commit finished work and write docs/progress/<task>.md: what is done, what is left, next step, open questions.
```

## CLAUDE.md inicial

Cole este bloco num arquivo CLAUDE.md na raiz do repositório do Lullaby. O Claude Code lê esse arquivo sozinho no começo de cada sessão. Junto com ele, salve este documento como `docs/PLAN.md` (exportar em Markdown).

```markdown
# Lullaby

Lullaby is a studio fork of Synfig Studio (GPL-3.0), aiming at Toon Boom Harmony parity for daily 2D production while staying lightweight.
The full task list, order and acceptance criteria are in docs/PLAN.md. Always work from it.

## How to work
- One task at a time, in PLAN.md order. Start a task only when its dependencies are merged.
- One branch and one PR per task, named after the task ID (e.g. t1.2-lipsync-audio). The PR says what changed, how to test, and whether each acceptance criterion is met.
- Plugin before core: if a task can be a Python plugin over .sif files, do it that way. Touch C++ only when the task says so.
- Before C++ work, read the code of the area first and post a short design in the PR before writing code.
- Ask before costly decisions: file format changes, UI toolkit changes, deleting Synfig code, anything hard to undo after merge.

## Compatibility
- Lullaby ships on Windows, Linux and macOS. A task is done only when it builds and passes tests on all three in CI. Use portable paths, file APIs and process calls; no OS-only shortcuts.
- Never break the .sif/.sifz/.sfg format. Synfig 1.4 scenes must open in Lullaby; Lullaby scenes without new features must open in Synfig.
- New layers and valuenodes use the lullaby_ prefix. Keep internal synfig:: names and folder layout so upstream merges stay cheap.
- Keep Synfig copyright notices. The About screen credits Synfig Studio.

## Quality
- Every task ships tests: pytest for plugins, the project test suite for C++. Test scenes live in tests/scenes/ and stay small.
- Run bench/run.py before opening a PR. A regression above 10% on any measure blocks the PR unless explained and approved.
- New render layers must be deterministic: the same frame renders identically on any machine, in any order.
- New UI code must also work in GTK 4: no Dialog::run(), event controllers instead of old event signals where GTK 3.24 has them, Gio actions and menus (see Fase 9).
- Lullaby must run well on Linux with 4 GB of RAM, an older CPU and an older GPU or none. Every cache has a size limit, every GPU feature has a CPU path, and no build flag requires a newer CPU.

## Layout
- synfig-core/: render engine, file IO, modules (layers, valuenodes, importers, targets) in synfig-core/src/modules.
- synfig-studio/: GTK (gtkmm) UI; panels in synfig-studio/src/gui/docks.
- plugins/: Python plugins; shared library in plugins/lib/lullaby_sif.
- bench/: benchmark scenes and runner. tools/: render_split.py and pipeline scripts. flamenco/: render farm job type.

## Language
- Code, comments and commit messages in English. UI strings go through the existing translation system, with Portuguese and English.

## Brand
- Name Lullaby. Colors: blue #73A7B3, pink #E596C4, ink #1F3A42, cream #FFF7EE. Fonts: Fredoka (titles), Nunito (UI).
```

## Fontes

- [Do Harmony ao Synfig](HARMONY-GAP.md) (análise completa e fontes de cada ferramenta)
- [brand/BRAND.md](../brand/BRAND.md)
- [Synfig: repositório oficial](https://github.com/synfig/synfig)
- [Synfig: notas da versão 1.5.0 (CMake, plugins de importação e exportação)](https://synfig.readthedocs.io/en/latest/releases/development/1.5.0.html)
- [Synfig: estrutura do código](https://synfig-docs-dev.readthedocs.io/en/latest/common/structure.html)
- [Synfig: plugins](https://synfig.readthedocs.io/en/latest/plugins.html)
- [Synfig: linha de comando](https://wiki.synfig.org/Synfig_CLI_syntax)
- [Controller Plugin, de Veer Metri](https://github.com/veermetri05/controller-plugin)
- [Fórum Synfig: IK para ossos](https://forums.synfig.org/t/inverse-kinematic-for-bones/3068)
- [Rhubarb Lip Sync](https://github.com/DanielSWolf/rhubarb-lip-sync)
- [cpsdqs/tvg, decodificador de .tvg](https://github.com/cpsdqs/tvg)
- [Flamenco: lista de comandos](https://flamenco.blender.org/usage/jobs-tasks-commands/commands)

* [Claude: como funcionam os limites de uso](https://support.claude.com/en/articles/11647753-how-do-usage-and-length-limits-work)
* [Claude: o que é o plano Pro](https://support.claude.com/en/articles/8325606-what-is-the-pro-plan)
* [Claude Code com o plano Pro ou Max](https://support.claude.com/en/articles/11145838-use-claude-code-with-your-pro-or-max-plan)
* [Modelos, uso e limites no Claude Code](https://support.claude.com/en/articles/14552983-models-usage-and-limits-in-claude-code)
* [Claude Code: configuração de modelos (opusplan, esforço, padrão no Pro)](https://code.claude.com/docs/en/model-config)
* [Claude: planos e preços](https://claude.com/pricing)
