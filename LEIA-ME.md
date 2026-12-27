# Demon's Crest – versão nativa pra Windows (recompilação estática)

*[English](README.md)*

O código original do jogo de SNES é traduzido pra C e compilado como programa nativo do Windows. Vídeo, DMA e som vêm do
[LakeSnes](https://github.com/angelo-wf/LakeSnes) (MIT). **Nenhum dado do jogo vem junto: é preciso ter a sua ROM Demon's Crest (USA).**

## Jogar

1. Baixe o `DemonsCrest-Recomp.zip` em [Releases](https://github.com/NatanAnile/Demon-s-Crest-Recomp/releases) e extraia numa pasta sua.
2. Abra o `DemonsCrest.exe` e escolha a sua ROM. Só a americana original serve; ROM modificada e de outras regiões são recusadas.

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

*Ainda não está no zip da 1.2.2: por enquanto, só compilando.*

Item *Randomizer* do menu inicial. Embaralha os itens do jogo dentro do próprio programa, com a sua ROM original: não gera nem pede ROM modificada. O mesmo nome de seed, com as mesmas opções, dá o mesmo jogo do Demon's Crest Open Randomizer (DCOR) 0.3.5.

- **Simples:** modo (Limitado, Clássico e Clássico Extra), dificuldade de 1 a 5, o que abre o castelo (5 Vellums, todos os chefes, as 4 crests de transformação ou todos os HPs) e extras: crest inicial sorteada, cabeçada como item, pular o Somulo e prevenção contra ficar preso.
- **Avançado:** nível da lógica, o que entra no sorteio, densidade, remoção de itens, ritmo, prioridade por item e mais. As opções podem ser salvas em presets `.json`, os mesmos do DCOR, na pasta `presets`.
- **Shopsanity** (no Avançado): os spells e as poções das lojas viram itens a achar, cada loja do mapa vende um item sorteado e o dinheiro vai até 9999.
- **Spoiler** na tela e, se você pedir, em texto na pasta `spoilers`.
- O progresso fica nos **estados salvos**, que levam a seed junto. A senha do jogo não guarda o progresso do randomizer.
- Preso num lugar? **Select** tira metade da vida a cada aperto; com 1 de vida, mata.

## Compilar

Precisa de Windows 10 ou mais novo, Python 3.9+ com `pip install ninja pillow` e Visual Studio 2022 com *Desenvolvimento para desktop com C++*.

```powershell
python recomp.py prepara "C:\pasta\Demon's Crest (USA).sfc"
python recomp.py tudo
python recomp.py joga
```

A primeira compilação leva alguns minutos. `python recomp.py` lista os comandos.

## Pacote pra quem só quer jogar

`python recomp.py pacote` gera `build/pacote/DemonsCrest-Recomp.zip`: um programa só, que pede a ROM da pessoa, recompila o jogo em código nativo x64, na memória (técnica copy-and-patch, cerca de 0,1 s), e roda esse código. Não interpreta a ROM, não precisa de compilador e não abre outro programa. Não leva nada da ROM, e só a americana original é aceita.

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
O que é de outros mantém a licença própria: o `nucleo/` é adaptado do LakeSnes, de angelo_wf e colaboradores (MIT, `nucleo/LICENSE.txt`), e a fonte da janela é a Roboto (Apache 2.0, `pacote/fontes/`). O SDL2 (zlib) é baixado na montagem.
Os logotipos do YouTube e da Twitch são dos seus donos e servem só de link pros canais.

Demon's Crest é marca registrada da Capcom. Todos os direitos estão reservados. Esse é um projeto de fã e sem fins lucrativos; a licença não cobre o jogo, que não vem junto.
