<p align="center">
  <img src="brand/lullaby-app-icon.svg" alt="Lullaby" width="96" height="96">
</p>

<h1 align="center">Lullaby</h1>

<p align="center">
  Animação 2D leve para produção diária — baseado no <a href="https://synfig.org/">Synfig Studio</a>.
</p>

<p align="center">
  <a href="https://github.com/pattchvs/lullaby/actions/workflows/lullaby-ci.yml">
    <img src="https://github.com/pattchvs/lullaby/actions/workflows/lullaby-ci.yml/badge.svg?branch=main" alt="Lullaby CI">
  </a>
  <img src="https://img.shields.io/badge/plataformas-Linux%20%7C%20Windows%20%7C%20macOS-73A7B3" alt="Plataformas: Linux, Windows, macOS">
  <a href="LICENSE">
    <img src="https://img.shields.io/badge/licen%C3%A7a-GPL--3.0-E596C4" alt="Licença GPL-3.0">
  </a>
</p>

---

## Sobre o projeto

O **Lullaby** é um fork de estúdio do [Synfig Studio](https://github.com/synfig/synfig) com foco em trazer o fluxo de trabalho diário do Toon Boom Harmony para um programa leve, aberto e multiplataforma (**Linux, Windows e macOS**).

- **Compatibilidade total de arquivos:** cenas `.sif`, `.sifz` e `.sfg` do Synfig 1.4/1.5 abrem no Lullaby, e cenas criadas no Lullaby sem recursos exclusivos continuam abrindo no Synfig oficial.
- **Convivência lado a lado:** executáveis (`lullaby` e `lullaby-render`), aplicativo e pasta de configurações são separados dos do Synfig, com importação opcional de preferências e plugins na primeira abertura.
- **Sincronização contínua com o upstream:** nomes internos e estrutura de diretórios do motor permanecem compatíveis para manter os merges do Synfig simples (`scripts/sync-upstream.sh`).

---

## O que já está pronto

- **Build, testes e empacotamento automáticos** nos três sistemas via GitHub Actions: AppImage (Linux), instalador NSIS (Windows) e `.dmg` Apple Silicon (macOS).
- **Identidade visual Lullaby:** ícone, tela de abertura, tela Sobre com créditos e licença GPL-3.0, temas claro e escuro na paleta da marca (`brand/BRAND.md`) e tradução em português e inglês.
- **Benchmark automatizado (`bench/`):** mede tempo de abertura, render final e redesenho da área de trabalho a cada PR, bloqueando regressões acima de 10%.
- **Biblioteca Python `lullaby_sif` (`plugins/lib/lullaby_sif/`):** leitura, edição, conversores, Library e diálogos para plugins sobre `.sif`, `.sifz` e `.sfg`.
- **Pipeline de produção e render farm:** modelo de repositório com Git LFS (`templates/production/`), render dividido em paralelo (`tools/render_split.py`) e tipo de job para o **Flamenco** (`flamenco/`).

---

## Roadmap

O plano completo com as 73 tarefas e critérios de aceite está em [docs/PLAN.md](docs/PLAN.md), e o estudo comparativo com o Harmony em [docs/HARMONY-GAP.md](docs/HARMONY-GAP.md).

| Fase | Escopo | Status |
| --- | --- | --- |
| **Fase 0 · Base** | Build/CI nos 3 sistemas, rebrand, benchmark, `lullaby_sif`, Git LFS e render farm | ✅ Concluída |
| **Fase 1 · Plugins** | Paletas, lip sync, câmera multiplano, Xsheet CSV, controles, breakdown, constraint, importação `.xstage`, templates (salvar e inserir) e sprite sheet | ✅ Tarefas prontas |
| **Fase 2 · Core e UI** | Desempenho da área de trabalho, IK, painel Xsheet, Python embutido ao vivo, onion skin avançado/Shift & Trace e grafo de valores | ✅ Tarefas prontas |
| **Fase 3 · Motor avançado** | Animação raster, câmera nativa, Curve Deformer, partículas determinísticas, linha texturizada e estudo de GPU | 🔄 Falta a câmera nativa |
| **Fase 4 · Node View** | Node View completa no estilo Harmony Premium (grafo de compositing no Cobra, Pegs, Composites, Cutters, efeitos e importação `.xstage`) | ✅ Tarefas prontas |
| **Fase 5 · Criar rigs do zero** | Nós com camadas prontas, seletor de camada de arte, deformadores criados na tela, juntas rápidas, peças presas na ponta do deformador, rigs reutilizáveis e balde de tinta | ✅ Tarefas prontas |
| **Fase 6 · Node View a par com o Harmony** | Edição rápida, propriedades animáveis, seleção ligada ao palco, grupos, mesclagem, efeitos, restrições, deformadores, controles e cache | 🔄 Em andamento |
| **Fase 7 · Desenho e animação do dia a dia** | Borracha e cortador vetoriais, troca de desenhos, pivô por desenho, mesa de luz, guias, ciclos, morphing e pintura avançada | ⬜ Planejada |
| **Fase 8 · Completar o que está em parte** | As 779 funções do Harmony que o Lullaby tem só em parte, em 30 tarefas (15 novas e 15 das fases 3, 6 e 7) | ⬜ Próxima |

---

## Compilar e empacotar

O sistema de build oficial é **CMake** (com Ninja). As instruções completas para Linux, Windows (MSYS2 UCRT64) e macOS (Apple Silicon / Homebrew) estão em **[docs/build.md](docs/build.md)**.

Resumo rápido no Linux (Ubuntu 24.04):

```sh
./1-setup-linux-native.sh
./2-build-cmake.sh
```

> **macOS:** os pacotes `.dmg` ainda não são assinados. Na primeira abertura, libere em **Ajustes do Sistema → Privacidade e Segurança → Abrir Mesmo Assim** (ou rode `xattr -dr com.apple.quarantine /Applications/Lullaby.app`).

---

## Documentação

| Guia | Conteúdo |
| --- | --- |
| [docs/build.md](docs/build.md) | Como compilar e gerar pacotes no Linux, Windows e macOS |
| [docs/changelog/CHANGELOG.pt_BR.md](docs/changelog/CHANGELOG.pt_BR.md) | Novidades de cada versão do Lullaby |
| [plugins/README.md](plugins/README.md) | Como criar e testar plugins Python com `lullaby_sif` |
| [docs/render-farm.md](docs/render-farm.md) | Render em lote, Git LFS e configuração da render farm no Flamenco |
| [bench/README.md](bench/README.md) | Como rodar o benchmark de desempenho e gargalos conhecidos |
| [brand/BRAND.md](brand/BRAND.md) | Regras da marca, paleta de cores, tipografia e assets |
| [docs/PLAN.md](docs/PLAN.md) | Plano de desenvolvimento completo (73 tarefas em 9 fases) |

---

## Estrutura do repositório

- `synfig-core/` — motor de render, leitura/gravação `.sif` e módulos (`synfig-core/src/modules`)
- `synfig-studio/` — interface gráfica em GTK (`gtkmm`)
- `plugins/` — plugins Python do Lullaby e a biblioteca compartilhada `plugins/lib/lullaby_sif`
- `bench/` — cenas de referência e executor do benchmark de desempenho
- `tools/` — scripts de pipeline (como `render_split.py`)
- `flamenco/` — tipo de job do Lullaby para a render farm Flamenco
- `templates/` — modelo de repositório de produção com Git LFS
- `packaging/` — empacotamento AppImage (Linux), NSIS (Windows) e `.dmg` (macOS)
- `brand/` — identidade visual e SVGs da marca
- `docs/` — planejamento, guias de build, render farm e análise técnica

---

## Créditos e licença

**Baseado no [Synfig Studio](https://synfig.org/). Licença [GNU GPL-3.0](LICENSE).**

Todos os avisos de copyright originais do Synfig Studio e de seus contribuidores permanecem preservados no código-fonte e na tela *Sobre* do programa.
