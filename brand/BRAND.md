# Lullaby · marca

Folha da marca completa (visual): Claude Design, "Lullaby — marca".

## Nome
- Lullaby, sempre com L maiúsculo em texto corrido.
- No logo, a palavra aparece em minúsculas: "lullaby".
- Créditos obrigatórios (tela Sobre, site, instalador): "Baseado no Synfig Studio. Licença GPL-3.0."

## Símbolo
Berço (redesign Pérola): a lua crescente embala o play. Na palavra, ela vira a letra u.
O ícone do app usa a mesma arte em todos os tamanhos, como na folha de logos (tela 13).

Arquivos (copiados do pacote Pérola, sem mudanças):
- lullaby-app-icon.svg: ícone do app, 1024 × 1024, fundo tinta com cantos arredondados
- lullaby-symbol.svg: símbolo para fundo claro
- lullaby-symbol-on-blue.svg e lullaby-symbol-on-dark.svg: símbolo para fundo azul e escuro
- lullaby-logo.svg: símbolo + palavra, para fundo claro (texto já em curvas)
- lullaby-logo-on-blue.svg e lullaby-logo-on-dark.svg: logo para fundo azul e escuro

Os PNG do programa (ícones, splash) e os bitmaps do instalador saem desses SVGs com
`python3 scripts/make-brand-assets.py`. Rode depois de mudar algo aqui e faça commit do resultado.

## Cores
| Nome | Hex | RGB | Uso |
| --- | --- | --- | --- |
| Azul | #73A7B3 | 115, 167, 179 | Cor principal: símbolo, logo, fundos de destaque, ícone |
| Rosa | #E596C4 | 229, 150, 196 | Destaque: a onda do símbolo, seleção, avisos suaves |
| Tinta | #1F3A42 | 31, 58, 66 | Texto e ícones de interface |
| Leite | #FFF7EE | 255, 247, 238 | Fundo claro |
| Texto secundário | #4A5F66 | 74, 95, 102 | Legendas e texto de apoio |
| Borda | #F1E4D6 | 241, 228, 214 | Bordas e divisórias em fundo claro |

Regras de contraste:
- Azul e rosa são claros demais para texto corrido sobre fundo claro. Texto vai em Tinta.
- Sobre o azul, texto em Tinta (contraste de cerca de 4,5:1). O logo em creme sobre azul é permitido por ser logotipo.

## Tipografia
- Fredoka (Google Fonts, licença OFL), pesos 600 e 700: logo e títulos.
- Nunito (Google Fonts, licença OFL), pesos 400 a 700: interface e textos.
- Ambas são livres e podem ser empacotadas com o programa nos três sistemas.

## Tema do programa (T0.2)
- Tema claro: fundo Leite, painéis brancos, texto Tinta, seleção Azul, destaques Rosa.
- Tema escuro: derivar do Tinta (#1F3A42) escurecido para fundos, Azul para seleção, Rosa para destaques. Conferir contraste mínimo de 4,5:1 para texto.
