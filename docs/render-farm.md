# Render em lote e render farm

Dois jeitos de renderizar uma cena em blocos de quadros. O resultado é igual,
quadro a quadro, ao de um render comum.

## Em uma máquina só

    python3 tools/render_split.py cena01.sif -o cena01.mp4 --jobs 4

Cada bloco abre a cena de novo, então cena pesada pede `--chunk` maior (48 ou mais) e
menos `--jobs`. `--frames 0-47` renderiza só um trecho e `--keep-frames pasta` guarda
os PNGs. Indique o programa com `--renderer`, se ele não estiver no PATH, e o FFmpeg
com `--ffmpeg`.

## Na farm, com o Flamenco 3

O [Flamenco](https://flamenco.blender.org) é grátis e tem duas partes: o **gerenciador**,
em uma máquina, e um **worker** em cada máquina que renderiza.

### 1. Pasta compartilhada

Todas as máquinas precisam enxergar a mesma pasta de rede, com as cenas e os renders.
No Windows, mapeie a pasta para uma letra (`S:`); o Flamenco não aceita `\\servidor\pasta`.

### 2. Lullaby em cada máquina

Instale a **mesma versão** em todas.

- **Windows:** nada a mais. Os programas ficam em `bin`, dentro da pasta do Lullaby.
- **macOS:** crie os dois atalhos abaixo.

      sudo mkdir -p /usr/local/bin
      for p in lullaby-render ffmpeg; do
        printf '#!/bin/sh\nLULLABY_TOOL=%s exec /Applications/Lullaby.app/Contents/MacOS/Lullaby "$@"\n' $p |
          sudo tee /usr/local/bin/farm-$p >/dev/null
        sudo chmod +x /usr/local/bin/farm-$p
      done

- **Linux:** instale o FFmpeg do sistema (`sudo apt install ffmpeg`), extraia o AppImage
  em `/opt/lullaby` e crie o atalho.

      chmod +x Lullaby-linux-x86_64.AppImage
      ./Lullaby-linux-x86_64.AppImage --appimage-extract
      sudo mv squashfs-root /opt/lullaby
      sudo tee /usr/local/bin/farm-lullaby-render >/dev/null <<'FIM'
      #!/bin/bash
      export APPDIR=/opt/lullaby
      for hook in "$APPDIR"/apprun-hooks/*.sh; do . "$hook"; done
      exec "$APPDIR/usr/bin/lullaby-render" "$@"
      FIM
      sudo chmod +x /usr/local/bin/farm-lullaby-render

### 3. Gerenciador

1. Baixe o Flamenco e abra o `flamenco-manager`. Siga o assistente e aponte a pasta
   compartilhada. Ele também pergunta do Blender, que o Lullaby não usa.
2. Crie a pasta `scripts` ao lado do `flamenco-manager` e copie `flamenco/lullaby-render.js`
   para dentro dela.
3. Feche o gerenciador, junte isto à parte `variables:` do `flamenco-manager.yaml`
   (ajuste os caminhos) e abra de novo:

```yaml
variables:
  lullabyRender:
    values:
      - platform: windows
        value: C:\Program Files\Lullaby\bin\lullaby-render.exe
      - platform: darwin
        value: /usr/local/bin/farm-lullaby-render
      - platform: linux
        value: /usr/local/bin/farm-lullaby-render
  ffmpeg:
    values:
      - platform: windows
        value: C:\Program Files\Lullaby\bin\ffmpeg.exe
      - platform: darwin
        value: /usr/local/bin/farm-ffmpeg
      - platform: linux
        value: /usr/bin/ffmpeg
  # Só para farms com sistemas misturados: a mesma pasta em cada um.
  pasta:
    is_twoway: true
    values:
      - platform: windows
        value: S:\
      - platform: darwin
        value: /Volumes/estudio
      - platform: linux
        value: /mnt/estudio
```

### 4. Workers

Abra o `flamenco-worker` em cada máquina. Ele acha o gerenciador sozinho na rede. Se não
achar, crie um `flamenco-worker.yaml` na pasta dele com:

```yaml
manager_url: http://IP-DO-GERENCIADOR:8080/
task_types: [blender, ffmpeg, file-management, misc]
```

Os renders do Lullaby usam o tipo `blender`, que os workers já aceitam por padrão.

### 5. Enviar uma cena

    python3 tools/flamenco_submit.py S:/filme/cena01.sif -o S:/renders/cena01.mp4 --manager http://IP-DO-GERENCIADOR:8080

Acompanhe pelo navegador, no endereço do gerenciador. Os quadros ficam ao lado do vídeo,
em `cena01-frames-<data>`; apague a pasta quando não precisar mais.

Não mude a cena nem as imagens enquanto o render roda: os blocos seguintes sairiam diferentes.

## Teste de aceite (Portão 0)

Com 3 máquinas ligadas, envie uma cena de 1 minuto. Depois renderize a mesma cena em uma
máquina só e compare:

    python3 tools/render_split.py cena01.sif -o sozinha.mp4 --chunk 100000 --jobs 1
    ffmpeg -v error -i sozinha.mp4 -map 0:v -f md5 -
    ffmpeg -v error -i S:/renders/cena01.mp4 -map 0:v -f md5 -

Os dois códigos têm que ser iguais. Se forem diferentes com sistemas misturados, repita
com 3 máquinas do mesmo sistema e avise: isso mostra se o problema é entre sistemas.
