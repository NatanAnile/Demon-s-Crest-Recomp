# Demon's Crest – versão nativa pra Windows (recompilação estática)

*[English](README.md)*

O código original do jogo de SNES é traduzido pra C e compilado como programa nativo do Windows. Vídeo, DMA e som vêm do
[LakeSnes](https://github.com/angelo-wf/LakeSnes) (MIT). **Nenhum dado do jogo vem junto: é preciso ter a sua ROM Demon's Crest (USA).**

## Jogar

1. Baixe o `DemonsCrest-Recomp-VERSÃO.zip` em [Releases](https://github.com/NatanAnile/Demon-s-Crest-Recomp/releases) e extraia numa pasta sua.
2. Abra o `DemonsCrest-VERSÃO.exe` e escolha a sua ROM. Só a americana original serve; ROM modificada e de outras regiões são recusadas.
3. Espere a montagem: o jogo é traduzido da sua ROM pra C e compilado no seu computador. Leva cerca de 1 minuto e só acontece na primeira vez (e em cada versão nova).

Não precisa instalar nada nem ter internet. Precisa de Windows 10 (1903) ou mais novo, de 64 bits. O programa não tem assinatura digital, então o Windows pode avisar: *Mais informações* e *Executar assim mesmo*.

## O que tem

- Menu em abas com a cara do jogo, montado na compilação a partir da sua ROM: tela cheia, tamanho da janela, volume, música e efeitos, idioma (português/inglês) e extras.
- Teclado e controle remapeáveis. O menu funciona com teclado, controle e mouse.
- **F1** pausa na hora e abre as opções.
- **Remover lentidão:** quando o jogo não termina o quadro a tempo, o console o repete. Aqui o relógio do vídeo espera o jogo. Quadro que já ficava pronto a tempo não muda. A carga de música, que congela o console por até um segundo, corre acelerada.
- **Quick Swap:** L e R trocam de crest sem pausar, só entre as que você tem. Dá pra desligar em *Extras* e trocar os botões em *Controles*.
- **Versão americana ou japonesa:** o Somulo da primeira luta como em cada uma (6 ou 3 golpes, bote e bola de fogo). Os textos não mudam.
- **Randomizer** embutido (veja abaixo).
- Ritmo dos quadros preso ao monitor.
- Estados salvos, avanço rápido, teclado e controle.

## Randomizer

*Vem no zip a partir da versão 1.3.0.*

Embaralha os itens do jogo: a cada seed, crests, HPs, talismãs e o resto mudam de lugar. Roda dentro do próprio programa, com a sua ROM original: não gera nem pede ROM modificada.

### Como começar

1. No menu inicial, entre em **Randomizer**.
2. Escolha as opções. A guia **Simples** basta pra jogar; a **Avançado** é pra quem quer controlar tudo. Vale a guia que estiver aberta ao clicar em *Jogar*.
3. Escreva um nome pra seed ou clique em **Sortear**.
4. Clique em **Jogar**. O **Spoiler** mostra onde está cada item, se você quiser ver.

**Pra jogar a mesma seed que outra pessoa**, usem o mesmo nome, as mesmas opções e a mesma versão deste programa.

### Modos

| Modo | O que é embaralhado |
|---|---|
| Limitado | crests, Potions, Vellums e talismãs |
| Clássico | o mesmo, mais os HPs |
| Clássico Extra | o mesmo, mais as recargas de HP e as moedas de 20G |
| Insano | o Clássico Extra e mais 24 lugares, um por sala |

No **Insano**, a seed escolhe em cada uma de 24 salas um pote, janela, gárgula, lápide, pilha de ossos ou estátua que *pode* guardar um item. Nunca há mais de um item desses por sala; o que não tiver item dá o drop normal do jogo.

A dificuldade vai de 1 a 5 e muda onde caem os itens fortes e quais truques o caminho pode exigir. A tela explica cada nível.

### Objetivo: o que libera a luta com o Phalanx

| Objetivo | O que fazer |
|---|---|
| 5 Vellums | achar os 5 Vellums |
| All Bosses | vencer os 15 chefes (o Trio the Pago, do minigame, não conta) |
| Chefes Sorteados | vencer os chefes que a seed escolher, de 4 a 12; você decide quantos |
| All 4 Main Crests | achar Earth, Air, Water e Time (não existe na dificuldade 5) |
| All HP | achar todos os HPs que estão fora do castelo |
| Todos os Talismãs | achar todos os talismãs que estão fora do castelo |

Normalmente o castelo do Phalanx só aparece no mapa com o objetivo cumprido. Com a opção **Phalanx aberto** ele aparece desde o início, mas a luta não: se faltar algo, o Phalanx diz o que é e expulsa você pro mapa.

Nos **Chefes Sorteados**, quem diz quais são os chefes é o Spoiler. Com o Phalanx aberto, ele mesmo também lista os nomes.

### Chefe final

| Opção | Como o jogo termina |
|---|---|
| Phalanx | no Phalanx, como no original |
| Dark Demon (Heaven Crest) | o Phalanx luta só até a 2ª forma e solta a Heaven Crest, que dá a forma Infinity. Ela abre o castelo do Dark Demon no mapa, e o jogo acaba nele |
| Dark Demon (direto) | o castelo do Dark Demon está no mapa desde o início. O Phalanx vira opcional: vencê-lo não dá item, só devolve pro mapa |

Pra chegar no Dark Demon é preciso a Earth Crest, algo que quebre blocos (Buster, Time ou Water), a Air Crest ou o Tornado pra subir, e a cabeçada.

### Extras

- **Prevenção Anti-Softlock:** muda pedaços do mapa onde dava pra ficar preso. Na dificuldade 5 fica sempre ligada.
- **Skip Somulo:** pula a luta da abertura e começa na primeira fase.
- **Randomizar Crest inicial:** começa com Fire, Buster, Claw ou Earth, à sorte. Se não for a Fire, ela vira um item a achar.
- **Randomizar Head Butt:** a cabeçada só funciona com o talismã Skull equipado.
- **Phalanx aberto:** explicado em *Objetivo*.

### Guia Avançado

- Escolhe o que entra no sorteio, o nível da lógica, a densidade, a remoção de itens, o ritmo, a prioridade de cada item e mais. Cada campo tem a explicação na própria tela.
- **Shopsanity:** os spells e as poções das lojas viram itens a achar, cada loja do mapa vende um item sorteado e o dinheiro vai até 9999.
- **Presets:** as opções podem ser salvas em arquivos `.json`, na pasta `presets`. Os do Demon's Crest Open Randomizer (DCOR) abrem aqui.

### Bom saber

- **Salve com F5.** O progresso fica nos **estados salvos**, que levam a seed junto. A senha do jogo não guarda o progresso do randomizer.
- **Ficou preso?** **Select** tira metade da vida a cada aperto; com 1 de vida, mata.
- O spoiler também pode ser salvo em texto, na pasta `spoilers`.

### Diferenças pro DCOR

O randomizer nasceu do DCOR 0.3.5, mas **a mesma seed não dá mais o mesmo jogo nos dois**. O que mudou aqui:

- A lógica só conta com o item de um pote quando você já pode ter algo que quebre pote no chão: Buster, Demon Fire, Vellum, Air, Earth, Water ou Time. O tiro Fire sozinho não conta.
- O modo Insano, os objetivos Chefes Sorteados e Todos os Talismãs, o Dark Demon como chefe final e o Phalanx aberto só existem aqui. Um preset que use essas opções não funciona igual no DCOR.

## Compilar

Precisa de Windows 10 ou mais novo, Python 3.9+ com `pip install ninja pillow` e Visual Studio 2022 com *Desenvolvimento para desktop com C++*.

```powershell
python recomp.py prepara "C:\pasta\Demon's Crest (USA).sfc"
python recomp.py tudo
python recomp.py joga
```

A primeira compilação leva alguns minutos. `python recomp.py` lista os comandos.

## Pacote pra quem só quer jogar

`python recomp.py pacote` gera `build/pacote/DemonsCrest-Recomp-VERSÃO.zip`: o programa e um compilador Clang. No computador da pessoa, ele:

1. pede a ROM e confere se é a americana original;
2. traduz o código do jogo de 65816 pra C (`src/traduz.c`, uns 7 MB de C);
3. compila com o Clang e liga tudo numa `jogo.dll` (`src/compila.c`);
4. roda o jogo compilado ao lado do interpretador por 900 quadros, pra conferir, e abre.

O C vai da memória direto pro compilador: durante a montagem, só o `jogo.a` (apagado em seguida) e a `jogo.dll` passam pelo disco, um de cada vez e a uns 2 MB por segundo. O zip não leva nada da ROM. `python recomp.py provapacote` usa o zip como quem baixou.

## Teclas

| Tecla | Ação | Tecla | Ação |
|---|---|---|---|
| Setas | andar | F1 / Esc | opções |
| X, Z, S, A | B, Y, A, X | F5 / F7 | salvar / carregar estado |
| Q, W | L, R (troca de crest) | F6 | próxima vaga (são 4) |
| Enter, Shift direito | Start, Select | F8 | remover lentidão liga/desliga |
| Tab (segurar) | avanço rápido, 8 velocidades | F11 | tela cheia |
| P / N | pausa / próximo quadro | F9 | código traduzido ou interpretado |

Dá pra trocar as teclas do jogo, da troca de crest, de salvar, carregar, vaga e avanço rápido na aba *Controles*, no teclado e no controle.

**Não publicar** `gerado/`, `build/` nem `saida/`: são derivados da ROM (já estão no `.gitignore`).

## Créditos e licença

Criado por **Natan Anile** ([YouTube](https://www.youtube.com/@NatanAnile), [Twitch](https://www.twitch.tv/natan_anile)). Auxílio de programação: Claude Opus 5.6.

Agradecimentos aos playtesters: BloodDJuan, GR_Planet, Thzero_On, MetroidGameplays, Asvel21.

O randomizer vem do Demon's Crest Open Randomizer (DCOR), também de Natan Anile, com colaboração do Asvel na lógica e nas ideias; o trabalho de FredYeye serviu de referência de conferência, sem código dele.

Copyright (C) 2026 Natan Anile. Este programa é software livre sob a [GNU General Public License, versão 3](LICENSE), e não tem garantia.
O que é de outros mantém a licença própria: o `nucleo/` é adaptado do LakeSnes, de angelo_wf e colaboradores (MIT, `nucleo/LICENSE.txt`), e a fonte da janela é a Roboto (Apache 2.0, `pacote/fontes/`). O SDL2 (zlib) e o Clang/LLVM (Apache 2.0 com exceções LLVM) são baixados na montagem.
Os logotipos do YouTube e da Twitch são dos seus donos e servem só de link pros canais.

Demon's Crest é marca registrada da Capcom. Todos os direitos estão reservados. Esse é um projeto de fã e sem fins lucrativos; a licença não cobre o jogo, que não vem junto.
