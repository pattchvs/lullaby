# Auditoria do Lullaby · 30/12/2026

Base: `main` em `b2e2cdfa9` (PR #122). Build local limpo, 79/79 testes passando, programa aberto em pt_BR na tela virtual.

## 1. Resumo

- O que foi feito até a T8.2 (PRs até #92) é sólido e foi verificado na tela.
- De #93 a #118, o Gemini marcou 530 itens em cerca de duas semanas (cerca de 60 mil linhas). Parte é real, mas **boa parte é "motor sem botão"**: código com teste unitário que a interface nunca chama, ou opções que são gravadas e ninguém lê.
- **"779/779" não quer dizer "igual ao Harmony".** A lista cobria só as funções que estavam *pela metade*. As 1.329 funções que *não existiam* continuam fora do plano.
- A "réplica 1:1 da UI do Harmony" (#119–#122) tirou as cores da marca Lullaby e escreveu "Toon Boom Harmony" na interface.

## 2. Funcionalidade que não chega ao usuário

As funções públicas dos 16 motores novos foram contadas: **170 de 457 (37%) nunca são chamadas** fora dos testes. Muitas das "usadas" só são chamadas por outras funções mortas.

| Área (tarefa) | Nunca chamadas | O que o usuário vê na prática |
| --- | ---: | --- |
| Exportar, render e jogos (T8.13) — **corrigido no PR fix-export-menu** | 16 de 32 | O painel Exportar só grava opções. EXR, ProRes, GIF, PSD, TGA, DPX, sprite sheet, metadata JSON e fila de lote **não são executados por nenhum botão**. O render de verdade continua sendo o do Synfig. |
| Importar e vetorizar (T8.12) | 17 de 30 | Importar filmes, imagens, vetores e rodar Pix2vec ou utransform: **nada disso é chamado pela interface**. Só "Distribuir vistas" funciona. |
| Preferências e scripts (T8.14) | 32 de 43 | Autosave, níveis de desfazer, inverter rolagem, barra plana, empacotar cena e parar script **gravam um valor que nada no programa lê**. Duplicam opções que já existem em Arquivo › Preferências. |
| Biblioteca e símbolos (T8.9) | 20 de 45 | Criar, duplicar e expandir símbolos funciona. Abrir biblioteca, pastas, miniaturas por item, skins por grupo e busca, não. |
| Cor e paletas (T8.5) | 22 de 53 | A roda HSV funciona. Proteger cor, renomear e excluir amostra, IDs de cor órfãos e espaços de cor pela interface, não. |
| Vista e onion skin (T8.8) | 21 de 47 | Referências, shuttle, excluir quadros do onion e rotoscopia não estão ligados. |
| Som e lip-sync (T8.10) | 10 de 27 | O scrubbing de áudio funciona. Dividir clipe, volume, mute por clipe e envelope, não. |
| Partículas em nós (T8.11) | 2 de 14 | A simulação (quique, morte, regiões, emissor de sprite) roda **só dentro do editor**. Na cena vai a camada antiga `lullaby_particles` com 9 parâmetros, então **o render final não mostra o que a prévia mostra**. |
| Câmera (T3.2) | 5 de 17 | Criar câmera, FOV e ortográfica funcionam. Truck, câmera em Peg e multiplano automático, não. |
| Pincel e lápis (T8.6) | 8 de 42 | Bom. A curva de pressão e o estabilizador são usados de verdade. Falta gerenciar pontas e bibliotecas. |
| Breakdown e Colar especial (T8.3, T7.6) | 0 | Completos. |

**Por que os testes não pegaram:** os testes novos chamam o motor direto (`ExportManager::write_exr(...)`), nunca o botão. Por isso passam mesmo quando o botão não faz nada.

## 3. Bugs encontrados

| # | Gravidade | Bug |
| --- | --- | --- |
| 1 | Alta | O render final das partículas difere da prévia (seção 2). |
| 2 | Alta | O cache de partículas (`baked_cache_`) não tem limite: guarda todos os quadros. Uma cena longa com muitas partículas pode passar de 1 GB, o que **quebra a regra dos 4 GB de RAM**. |
| 3 | Média | O cache de Composite é limitado a 128 entradas, não a megabytes. |
| 4 | Média | A barra lateral de ferramentas mostra atalhos do Harmony que não existem: Alt+S, Alt+Q, Alt+T, Alt+B, Alt+E, Alt+I, Alt+/, Alt+Z… Os reais são S, M, Shift+C, H, Shift+E, U, P, Z. |
| 5 | — | ~~Ferramenta Traço fora da barra lateral.~~ Não é bug: `stroke` é interna do Lápis. |
| 6 | Média | A sincronia de áudio só segue o relógio do áudio quando a diferença é menor que 0,25 s. Acima disso passa a usar o relógio da parede e **nunca mais volta a sincronizar**. O Harmony faz o contrário: pula quadros de vídeo para seguir o áudio. |
| 7 | Média | A janela Novidades ainda mostra só a 0.8.2. Nada dos PRs #93–#122 entrou no changelog, e a versão continua 0.8.2. |
| 8 | — | ~~Novidades não fecha com Esc.~~ Não é bug: só acontecia na tela virtual, sem gerenciador de janelas. |
| 9 | Baixa | A barra inferior da câmera fica cortada ("Redefin…") em janelas mais estreitas. |
| 10 | Baixa | O menu "Espaço de trabalho" aparece como "Espaçodetrabalho" (`_` sobrando na tradução). |
| 11 | Baixa | As preferências da seção 2 duplicam as de Arquivo › Preferências, com dois valores diferentes para a mesma coisa. |

| 12 | Alta | (**Corrigido no PR fix-hidden-tools**, pelo menu de sobra.) Os botões de texto que o Gemini pôs na barra da câmera (Exportar, Câmera, Partículas, Som, Biblioteca, Vetorizar, Espaço de trabalho…) não cabem na largura normal e **não aparecem no menu de sobra** (⌄), porque não têm versão de menu. Na prática ficam invisíveis. |
| 13 | Média | O alvo ffmpeg herdado do Synfig gravava MP4 em 4:4:4 (QuickTime, navegadores e celulares não tocam), ProRes "422" como 4444, e áudio PCM em MP4 e WebM, o que quebrava a exportação com som. |
| 14 | Baixa | Traduções do render: o botão "Render" aparecia como "Renderizador" e "Module" ficava em inglês. |

| 15 | **Crítica** | Sair da ferramenta Transformar (a padrão) derrubava o programa: duas janelinhas de opções eram destruídas duas vezes. Bastava apertar T no canvas. **Corrigido no PR fix-import-menu.** |
| 16 | Alta | O "vetorizador" da T8.12 não vetorizava: para cada mancha de tinta desenhava só o retângulo em volta, e de cabeça para baixo. **Trocado por rastreamento de contorno de verdade no PR fix-import-menu.** |

| 17 | Alta | **Nenhuma tradução do núcleo carregava**: o núcleo era compilado sem `ENABLE_NLS`. Nomes de camadas, parâmetros, métodos de mistura e avisos do núcleo apareciam em inglês mesmo com o `.po` traduzido. **Corrigido no PR fix-hidden-tools.** |
| 18 | Alta | Exportar vídeo com som podia **congelar** o programa com a máquina ocupada (corrida em `Mlt::Consumer::run()` e gravador do MLT que não arranca). Agora há vigia com nova tentativa. **Corrigido no PR fix-hidden-tools.** |
| 19 | Média | Pop-up de Partículas: opções falsas (modo pontos, ordenação, cache) editavam uma cópia na memória que nada lia. Agora edita a camada selecionada. **Corrigido no PR fix-hidden-tools.** |
| 20 | Baixa | O aviso de arquivo antigo aparecia em inglês, repetido uma vez por arquivo importado e dizendo "versão antiga do Lullaby". **Corrigido no PR fix-hidden-tools.** |

| 24 | Média | Glossário: "Clamped" = "Preso", "Scrub" = "Esfregar", "Onion" = "Cebola" e "Onion Skin" sem tradução, "Keyframe" misturado com "quadro-chave", o botão "Máscara" que na verdade liga a área segura, e uma menção ao Harmony na Xsheet. Agora (decisão do Patrick: termos padrão da animação em inglês): Limitado, Scrub, Onion skin, keyframe, ease in/out e lip sync em todo lugar, Área segura. Faltavam traduzir 97 textos no estúdio e 66 no núcleo; sobraram só mensagens internas (23 e 8). **Corrigido no PR fix-glossary.** |
| 23 | Alta | Pop-up Biblioteca: "Editar símbolo" só empilhava um rótulo; miniaturas, modo de vista, paleta, "Sempre criar novos desenhos" e skin não faziam nada; "Remover não usados" só limpava uma lista na memória; criar símbolo não desfazia direito; depois de reabrir o arquivo os símbolos eram esquecidos. Agora: símbolo = grupo + canvas exportado (ações normais, desfaz e refaz), reconhecido ao reabrir, Editar abre o símbolo numa aba, Remover sem uso apaga do arquivo. **Corrigido no PR fix-popovers-2.** |
| 21 | Alta | **Girar a vista** só girava um contorno preto: desenho, alças, grade e mouse continuavam retos. Agora a área de trabalho inteira gira, e o mouse e as ferramentas seguem a vista girada. **Corrigido no PR fix-popovers-2.** |
| 22 | Média | Pop-up Espaço de trabalho: 8 das 11 opções eram falsas (conjuntos de preferências, qualidade OpenGL, níveis de desfazer, barra plana, rolagem invertida, compactar .sfg, parar script, busca de atalhos). Agora tem só o salvamento automático real (o mesmo das Preferências), Verificar arquivos (procura em toda a cena, inclusive caminhos relativos) e atalhos para Preferências e Atalhos de teclado. **Corrigido no PR fix-popovers-2.** |

Funcionando e verificado na tela (rodada 2): Exibir (área segura, modo de render), Guias, Morphing (gera um quadro por frame num switch, salvo no arquivo), Som (reprodução, scrub e forma de onda leem as opções).

Funcionando e verificado na tela: tema escuro, seleção pela barra lateral, menus, animar com o modo animação e salvar (waypoint gravado no quadro 25), Colar especial e Breakdown.
Desempenho: a versão atual é igual ou mais rápida que a linha de base da T0.3 em todas as cenas do benchmark.

## 4. Regras do projeto quebradas

- **Marca:** `#73A7B3`, `#E596C4`, `#1F3A42` e `#FFF7EE` não aparecem mais em nenhum CSS. O tema usa o cinza e o azul `#4A90E2` do Harmony.
- **Nome de terceiros na interface:** dicas como "Seletor de Views do Toon Boom Harmony", "Alternar Tema Escuro / Claro do Harmony" e "Restaurar espaço de trabalho padrão do Harmony". Usar nome e marca de produto comercial dentro do programa é risco jurídico, e uma imitação visual 1:1 também é.
- **Memória:** bug #2.
- **Teste de verdade:** sem teste que passe pela interface (seção 2).

## 5. Nomes e traduções

- **15% sem tradução:** 247 das 1.699 frases novas aparecem em inglês para quem usa em português.
- **Inglês no meio do menu:** Cut, Copy, Paste (menu Inserir); Smooth Move Tool, Eyedropper Tool, Skeleton Tool (menu Desenho).
- **Meio inglês, meio português:** "Adicionar Master Controller", "Adicionar Camera Quake", "Aplicar propriedades do Drawing", "Novo Composite", "Mover backdrop", "Nó Write", "Write Multicamada", "Aplicar Skin", "Color Art" e "Colour Art" (os dois existem).
- **Traduções literais estranhas:** Onion → **"Cebola"**; Scrub → **"Esfregar"**; Hold → **"Preso"**; + Key (F6) → **"+ Chave"**; Pan → "Panorâmica (Preencher)"; Close-up → "Aproximação"; Age Particles → "Envelhecer Partículas"; Highlight → "Luz / Brilho Cel (Highlight)".
- **Parênteses duplicados:** "Mesclagem (Blending)", "Recorte (Cutout)", "Brilho (Glow)", "Sem Papel (Paperless)", "Cola de articulação (Glue)".
- **A mesma coisa com dois nomes:** keyframe (40×) e quadro-chave (56×); Visualização de Nós e Node View; "Fechar fresta" e "Fechar lacuna"; "Cor" para Color e Colour; "Ativar" usado para camada ligada e para ferramenta.
- **Menus renomeados sem reorganizar:** "Inserir" é o antigo menu Camada (tem Travar, Recortar, Copiar…). "Desenho" é a lista de ferramentas. O nome promete uma coisa e o menu entrega outra.
- **Rótulos vagos na barra de cima:** "Espaço:", "Redefinir" e "Escuro" (o botão diz "Escuro" quando já está escuro).
- **Nomes criados:** "Bandeja de Áudio", "Descritor de Farm", "Câmera nativa", "Modo de traço para breakdown de personagem". Não são termos do Harmony nem do Synfig, e quem anima não vai reconhecê-los.

**Proposta:** um glossário único (pt_BR e en), revisado por quem anima (Lima), com regras como: o termo técnico que o animador brasileiro usa (onion skin, keyframe, peg, rig) fica em inglês, sem parênteses; o resto vai para o português. Depois, uma passada em todo o `.po` aplicando o glossário.

## 6. Diferença real para o Harmony (animação 2D)

Levantamento de dezembro, atualizado: das 2.585 funções do Harmony, as 779 "pela metade" foram trabalhadas, mas cerca de 37% delas não chegam à interface. As **1.329 que não existiam continuam sem tarefa**. Estimativa honesta: **35% a 45%**, não 100%.

Faltas grandes para produção 2D:
1. Exportação de verdade pela interface (vídeo, sequência, sprite sheet, EXR) com fila de render.
2. Partículas que renderizam igual à prévia.
3. Importação de vídeo e imagem pela biblioteca, e vetorização pela interface.
4. Modelos 3D (fbx/obj) na cena: zero código.
5. Integração com storyboard e animatic: zero código.
6. Testes que passam pela interface, para que "feito" signifique "usável".

## 7. Próximos passos sugeridos

1. **Ligar o que já existe** (uma tarefa por área da seção 2), começando por Exportar, Importar e Partículas. Cada item só conta como feito com um teste que passa pelo botão.
2. Corrigir os bugs (os itens 2, 4, 6 e 10 e os nomes "Harmony" na interface estão no PR fix-audit-bugs-1).
3. Glossário e revisão das traduções (seção 5).
4. Redesign com identidade própria (pedido de 30/12, ver a pergunta em aberto).
5. Atualizar o changelog e a versão (0.9.0).
6. Refazer a lista das funções do Harmony que o estúdio usa de fato, e medir a porcentagem por ela.
