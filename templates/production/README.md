# Nome da produção

Modelo de repositório para uma produção no Lullaby.

| Pasta | O que vai nela |
| --- | --- |
| `personagens/` | Um `.sif` por personagem, com as imagens ao lado |
| `cenarios/` | Fundos |
| `audio/` | Vozes, música e efeitos |
| `cenas/` | Um `.sif` por plano |
| `renders/` | Vídeos prontos (fica fora do Git) |

## Começar uma produção

1. Instale o [Git LFS](https://git-lfs.com) e rode `git lfs install` uma vez em cada máquina.
2. Copie esta pasta, incluindo `.gitattributes` e `.gitignore`.
3. Dentro dela: `git init`, `git add .`, `git commit -m "Início"`.
4. Crie um repositório **privado** e envie. Confira antes a cota de LFS do serviço: vídeo e
   arquivos de pintura enchem o plano grátis depressa.

## Regras

- **Salve as cenas como `.sif`**, não `.sifz` nem `.sfg`. Só assim o Git mostra o que mudou.
- Use caminhos relativos: deixe as imagens e os sons dentro deste repositório.
- Uma pessoa por cena de cada vez. O Git não junta bem duas edições do mesmo `.sif`.
- Antes de começar o dia, `git pull`. Ao terminar uma cena, commit e `git push`.
