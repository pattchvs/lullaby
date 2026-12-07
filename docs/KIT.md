# Kit do Lullaby para o Claude Code

Este kit tem tudo o que o Claude Code precisa para começar a transformar o Synfig Studio no Lullaby, em Windows, Linux e macOS.

## O que tem aqui

| Arquivo | Para quê |
| --- | --- |
| CLAUDE.md | Regras de trabalho. O Claude Code lê sozinho no começo de cada sessão. |
| PROMPT.md | Os prompts prontos: primeira sessão, começar e continuar tarefa, fechar sessão, abrir PR, revisão de portão. |
| docs/PLAN.md | As 27 tarefas, a ordem, quem faz (Sonnet, opusplan ou Opus) e os 15 sprints. |
| docs/HARMONY-GAP.md | A análise de cada ferramenta do Harmony e como recriar no Synfig. As tarefas citam os itens como "guia N". |
| docs/progress/TEMPLATE.md | Modelo do recado que cada sessão deixa para a próxima. |
| brand/ | Marca: regras, cores, fontes, símbolo, logo e ícone do app em SVG. |
| .claude/settings.json | Deixa o Sonnet como modelo padrão neste projeto. |
| .claude/commands/ | Comandos /start-task, /end-session e /sprint-status. |

## Como começar

1. Instale o Claude Code e entre com a conta do plano Pro. Não defina a variável ANTHROPIC_API_KEY, senão o uso é cobrado pela API.
2. Faça um fork de github.com/synfig/synfig na conta do estúdio e clone na sua máquina.
3. Copie todo o conteúdo deste kit para a raiz do clone (inclusive a pasta oculta .claude) e faça um commit: "Add Lullaby planning kit".
4. Abra o terminal na raiz do clone e rode `claude`.
5. Cole o prompt "1. Primeira sessão" do PROMPT.md.

## No dia a dia

- Uma sessão por janela de 5 horas, até 5 por semana. A tabela de sprints do docs/PLAN.md diz a tarefa e o modo de cada sessão.
- Comece cada sessão com `/clear` e `/start-task <ID>`.
- Olhe o `/status`. Perto de 80% da cota, rode `/end-session`.
- `/sprint-status` mostra onde o projeto está.
- Evite usar o chat do claude.ai durante a sessão de código: os dois gastam a mesma cota.

## Decisões que esperam o estúdio

O Claude Code vai parar e perguntar antes destas:

- Conta Apple Developer para assinar o app no macOS (T0.1).
- Usar ou não o decodificador de arquivos .tvg do Harmony (T1.8).
- Desenho da API de Python embutido (T2.4).
- Mudança no formato de arquivo para a câmera (T3.2).
- Escolha das cenas reais do estúdio para o benchmark (T0.3).

## Licença

O Lullaby deriva do Synfig Studio e é GPL-3.0. Mantenha os avisos de copyright do Synfig. Se o estúdio distribuir o programa para fora (por exemplo, para freelancers), o código-fonte tem que ir junto.
