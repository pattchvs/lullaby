# Prompts para o Claude Code

Copie e cole estes prompts no Claude Code, dentro da pasta do repositório do Lullaby.
O primeiro é usado uma vez só, na primeira sessão. Os outros são para o dia a dia.

Antes de colar qualquer prompt, confira o modo da sessão na tabela de sprints do docs/PLAN.md e troque o modelo:

- Modo S: `/model sonnet`
- Modo P: `/model opusplan`
- Modo O: `/model opus`

---

## 1. Primeira sessão (sprint 1, modo S)

```
/clear
```

```
Você vai trabalhar no Lullaby, uma versão do Synfig Studio mantida pelo nosso estúdio de animação. O objetivo é chegar ao nível do Toon Boom Harmony no trabalho do dia a dia, continuando leve e rodando em Windows, Linux e macOS.

Antes de qualquer coisa, leia nesta ordem:
1. CLAUDE.md (regras de trabalho, valem sempre)
2. docs/PLAN.md (as 27 tarefas, a ordem, os modelos e os sprints)
3. Só a parte de docs/HARMONY-GAP.md que a tarefa atual citar (o número "guia N")

Fale comigo em português. Código, comentários e commits em inglês.

Estamos no sprint 1. A primeira tarefa é a T0.1 (fork, build com CMake e CI nos três sistemas).

Comece assim:
1. Confira o estado da pasta atual: se já é um clone do synfig/synfig, se há um remoto upstream, se o Git LFS está instalado. Me diga o que encontrou.
2. Proponha o plano da T0.1 em passos curtos, com os arquivos que pretende criar ou mudar e como vai testar em Windows, Linux e macOS.
3. Espere minha aprovação antes de mudar qualquer arquivo.

Esta sessão tem limite de uso. Quando eu disser "fim da sessão", faça commit do que estiver pronto e escreva docs/progress/T0.1.md com o que foi feito, o que falta, o próximo passo e as dúvidas.
```

---

## 2. Começar uma tarefa nova

Troque `T1.2` pelo ID da tarefa.

```
/clear
```

```
/start-task T1.2
```

Se preferir sem o comando:

```
Leia CLAUDE.md e a seção da tarefa T1.2 em docs/PLAN.md (e a parte de docs/HARMONY-GAP.md que ela cita). Confira se as dependências dela já estão no branch principal. Crie o branch t1.2-<nome-curto>, proponha o plano em passos curtos com arquivos e testes, e espere minha aprovação.
```

---

## 3. Continuar uma tarefa de outra sessão

```
/clear
```

```
/start-task T1.2
```

O comando detecta o recado em docs/progress/T1.2.md e continua de onde parou. Sem o comando:

```
Leia CLAUDE.md, a seção da T1.2 em docs/PLAN.md e docs/progress/T1.2.md. Continue a tarefa a partir do "próximo passo" do recado. Antes de mexer em mais de 2 ou 3 arquivos, me mostre o plano.
```

---

## 4. Fechar a sessão (antes de chegar ao limite)

Olhe o `/status`. Perto de 80% da cota da janela de 5 horas:

```
/end-session
```

Sem o comando:

```
Fim da sessão. Pare onde está, rode os testes relacionados ao que mudou, faça commit do que está pronto e escreva docs/progress/<tarefa>.md com: feito, falta, próximo passo, dúvidas abertas. Seja breve.
```

---

## 5. Abrir o pull request de uma tarefa pronta

```
A tarefa está pronta. Rode o build e os testes completos, rode bench/run.py (se já existir) e abra o PR com: o que mudou, como testar, cada critério de aceite da tarefa no PLAN.md marcado como cumprido ou não, e o resultado do benchmark. Depois apague docs/progress/<tarefa>.md no mesmo PR.
```

---

## 6. Revisão de portão (modo O, uma vez por fase)

```
/model opus
```

```
Revisão do portão <N>. Leia docs/PLAN.md e liste os PRs da fase <N>. Para cada tarefa da fase, confira o critério de aceite contra o código e os testes do branch principal. Me entregue: o que está cumprido, o que não está, riscos para a próxima fase e se a ordem da próxima fase deveria mudar. Não altere código nesta sessão.
```
