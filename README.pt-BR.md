<div align="center">

<img src="assets/logo.svg" width="96" height="96" alt="Logo do Standin: uma seta de terminal creme entrando em cena atrás do contorno de outra">

# Standin

**Mesmo comando. Dublê mais rápido.**

[![Licença: MIT](https://img.shields.io/badge/license-MIT-ff5a36)](LICENSE)
[![Nix flake](https://img.shields.io/badge/Nix-flake-17120e)](#instalação)

[English](README.md) · **Português (Brasil)**

</div>

Seu agente digita `du`, `rg` e `fd`, porque foram esses os nomes que ele aprendeu no treinamento. O Standin dá um dublê a
cada um: um programa mais rápido que responde pelo mesmo nome.

Nenhum prompt muda e não há nada novo para aprender. Quando o dublê não pode fazer a cena, o original faz, e o seu agente
nem precisa saber.

## Ache a diferença

![Duas sessões do Claude Code, lado a lado, rodam du -sh na mesma pasta e dão a mesma resposta em tempos diferentes](https://raw.githubusercontent.com/Castrozan/standin/69b4213b5b33af4503829db5507a84d89ef2d402/standin-demo.gif)

Duas sessões gravadas do Claude Code, em inglês, com o mesmo prompt e os mesmos 300.000 arquivos inventados, em um Mac
ocupado com outro trabalho. À esquerda, o `du` demorou tanto que o Claude Code o mandou para segundo plano e o agente teve
de voltar para buscar a resposta. Tempo real, nada foi acelerado. Avisos da conta e caminhos temporários foram ocultados.

[Assista ao filme narrado, em inglês](https://github.com/user-attachments/assets/e02c9ff1-aedd-4ba4-a251-38cacd3b1776)

## Como funciona

![Um agente digita du. O Standin manda para um dublê mais rápido, para o original quando as regras pedem, e de volta ao original quando o dublê falha](assets/how-it-works.pt-BR.svg)

| # | O que acontece | Quem responde |
| --- | --- | --- |
| 1 | Suas regras confiam este comando ao dublê | O dublê |
| 2 | Suas regras deixam este comando com o original | O original |
| 3 | O dublê não existe, quebra ou recusa o comando | O original |
| 4 | O arquivo de regras não existe ou está quebrado | O original |

As regras são um único arquivo pequeno, e uma mudança vale a partir do próximo comando. `standin explain du -sh .` diz quem
responderia, e `standin off` devolve tudo aos originais.

Uma regra pode valer para um só subcomando: `standin set "git status" PROGRAMA` deixa o resto do `git` com o original.

Uma regra também pode acrescentar uma opção. No Mac, `git grep -E` ignora `\b` em silêncio, e `add-after = -E -P` faz o
mesmo Git encontrar.

O `jq` quase sempre lê de um pipe, e um pipe não pode ser lido duas vezes. As regras dele dizem `single-run = yes`: depois
que o dublê começa, só ele roda, e se quebrar você vê a falha em vez de meia resposta.

## Instalação

Você precisa do [Nix](https://nixos.org/download/) em um Mac com Apple Silicon ou em Linux x86-64.

**1. O Standin**

```sh
nix profile install github:Castrozan/standin
```

**2. Os dublês.** O Standin inclui só o `rg-grep`. Estes quatro vêm da [Blood](https://github.com/anomalyco/blood), uma linguagem
jovem que se declara em pré-alfa inicial, e são compilados do código-fonte dela.

```sh
git clone --depth 1 --branch v0.0.30 https://github.com/anomalyco/blood
cd blood
for app in bdu bfd bgrep bjq; do
  nix run github:grisetio/blood-nix -- build apps/$app -o ~/.local/bin/$app
done
```

O `ffmpeg` e o `ffprobe` ficam com o [smear](https://github.com/alecharmon/smear), também escrito em Blood. Eu o compilo
com [os codificadores com perda desligados](https://github.com/Castrozan/.dotfiles/blob/main/machine-configuration/terminal/standin/smear-package.nix),
então o original continua fazendo toda codificação que poderia custar qualidade. Sem o smear, as regras apenas rodam os
originais.

O `rg-grep` vem com o Standin. Ele transforma um comando `grep` em um `rg`, então um padrão largo como
`grep -o '.\{900\}palavra.\{500\}'` em linhas de alguns megabytes termina na hora, em vez de rodar por minutos. O que o `rg`
não sabe responder vai para o seu próprio `grep`.

**3. As regras.** Comece pelas
[que eu uso todos os dias](https://github.com/Castrozan/.dotfiles/blob/main/machine-configuration/terminal/standin/config):

```sh
mkdir -p ~/.config/standin
curl -o ~/.config/standin/config https://raw.githubusercontent.com/Castrozan/.dotfiles/main/machine-configuration/terminal/standin/config
standin link
```

**4. O seu shell.** Coloque isto no fim do arquivo de inicialização dele e abra uma nova sessão do agente:

```sh
export PATH="$HOME/.local/share/standin/bin:$PATH:$HOME/.local/bin"
```

`standin list` mostra cada dublê e avisa quando algo o esconde. Qualquer outra dupla funciona do mesmo jeito:
`standin set NOME PROGRAMA`.

## O que foi medido

Um projeto inventado com 300.000 arquivos. Medianas, com a mesma resposta dos dois em todas as vezes.

| # | Comando | Original | Com o Standin |
| --- | --- | --- | --- |
| 1 | `du -sh` em tudo, Mac ocupado | 13,0 s | 1,4 s |
| 2 | `du -sh` em tudo, Linux tranquilo | 1,30 s | 0,14 s |
| 3 | `fd` por um nome de arquivo, Linux tranquilo | 0,14 s | 0,06 s |
| 4 | `rg` em 45.000 arquivos pequenos, Linux tranquilo | 0,08 s | 0,05 s |
| 5 | `rg` em todos os 2,5 GB, Linux tranquilo | 2,2 s | 2,4 s |

É no `du` que você sente a diferença. As buscas já são rápidas e, em gigabytes, o dublê é um pouco mais lento.

No Linux, 1.626 comandos que agentes realmente digitaram foram repetidos dos dois jeitos, e o dublê assumiu cerca de
1.570 deles. Dois responderam diferente, ambos padrões do `fd` com erro de digitação, e as regras agora deixam esse tipo
com o original. A mesma verificação ainda não terminou no macOS.

`jq` em um Mac tranquilo, pegando um campo de cada registro:

| # | Entrada | Original | Com o Standin |
| --- | --- | --- | --- |
| 1 | 14 MB | 158 ms | 17 ms |
| 2 | 1,4 MB | 19 ms | 5 ms |
| 3 | 1 KB | 2,5 ms | 3,4 ms |

No Mac, as menores entradas custam cerca de um milissegundo a mais. No Linux elas também ficam mais rápidas.

`ffmpeg` e `ffprobe` no Linux, com um vídeo pronto de 40 segundos:

| # | Tarefa | Original | Dublê |
| --- | --- | --- | --- |
| 1 | `ffprobe` perguntado sobre alguns campos | 0,06 s | 0,006 s |
| 2 | Copiar sem codificar | 1,34 s | 0,02 s |
| 3 | Um quadro em PNG | 0,55 s | 0,11 s |
| 4 | O som de um vídeo, em WAV | 0,12 s | 0,04 s |

A linha 1 passou pelo standin, e as 198 respostas foram idênticas. As linhas 2 a 4 rodaram o smear diretamente. De 983
comandos `ffmpeg` que agentes digitaram, ele assumiu 205. Codificação, folhas de contato e volume ficam com o original.

## Privacidade

O Standin não tem servidor, não envia nada e não guarda registro dos seus comandos.

## Da mesma oficina

O [Wellput](https://github.com/Castrozan/wellput) mantém as respostas de um agente curtas e claras.
O [Wellkept](https://github.com/Castrozan/wellkept) guarda o que vocês combinaram.

## Licença

O Standin usa a [licença MIT](LICENSE).
