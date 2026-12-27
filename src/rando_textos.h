// GERADO por ferramentas/sorteio.py a partir do DCOR 0.3.5 (Natan Anile). Não editar: mudar lá e rodar recomp.py sorteio --tabelas.
#pragma once

static const char* const t_tab_simple[2] = {"Simples", "Simple"};
static const char* const t_tab_adv[2] = {"Avançado", "Advanced"};
static const char* const t_diff[2] = {"Dificuldade", "Difficulty"};
static const char* const t_go[2] = {"Objetivo", "Goal"};
static const char* const t_mode[2] = {"Modo", "Mode"};
static const char* const t_extras[2] = {"Extras", "Extras"};
static const char* const t_seed[2] = {"Seed", "Seed"};
static const char* const t_seed_ph[2] = {"Deixe em branco para uma seed aleatória...", "Leave blank for a random seed..."};
static const char* const t_roll[2] = {"Sortear", "Roll"};
static const char* const t_on[2] = {"ligado", "on"};
static const char* const t_off[2] = {"desligado", "off"};
static const char* const t_soon[2] = {"(em breve)", "(coming soon)"};
static const char* const t_no_d5[2] = {"(não na dificuldade 5)", "(not on difficulty 5)"};
static const char* const t_locked_removal[2] = {"(com remoção de itens)", "(with item removal)"};
static const char* const t_locked_crests[2] = {"(precisa das Crests na pool)", "(needs Crests in the pool)"};
static const char* const t_locked_anti[2] = {"(obrigatória com remoção de 4)", "(required with removal of 4)"};
static const char* const t_locked_key[2] = {"(item-chave com o Head Butt)", "(key item with Head Butt)"};
static const char* const t_fixed_crests[2] = {"(fixa)", "(locked)"};
static const char* const t_early_none[2] = {"nenhum", "none"};
static const char* const t_summary[2] = {"Resumo", "Summary"};
static const char* const t_modos[4][2] = {
  {"Limitado", "Limited"},
  {"Clássico", "Classic"},
  {"Clássico Extra", "Classic Extra"},
  {"Insano", "Insane"},
};
static const char* const t_modos_desc[4][2] = {
  {"Randomiza apenas Crests, Potion, Vellums e Talismãs. HP permanecem vanilla.", "Randomizes only Crests, Potion, Vellums and Talismans. HP stay vanilla."},
  {"Randomiza Crests, Potion, Vellums e Talismãs e HP.", "Randomizes Crests, Potion, Vellums, Talismans and HP."},
  {"Randomiza Crests, Potion, Vellums e Talismãs, HP, Refil de HP em bosses e potes e potes de moedas 20G.", "Randomizes Crests, Potion, Vellums, Talismans, HP, HP refills from bosses and pots, and 20G coin pots."},
  {"Randomiza todos os itens em todos os potes, estátuas de gárgula, estátuas quebráveis por Earth Crest, janelas da Fase 2, blocos na parede da fase 6.", "Randomizes every item in every pot, gargoyle statue, Earth Crest breakable statue, Stage 2 windows and Stage 6 wall blocks."},
};
static const char* const t_dif_desc[5][2] = {
  {"Itens fortes nas esferas 1 a 3, mais HP no começo. No início do jogo, no máximo 3 crests/Armor. A lógica aceita a Armor no lugar da Water Crest em alguns checks debaixo d'água.", "Strong items in spheres 1 to 3, more HP at the start. Early game: at most 3 crests/Armor. The logic accepts the Armor instead of the Water Crest for some underwater checks."},
  {"Itens fortes nas esferas 2 e 3, mais HP no começo. No início do jogo, no máximo 2 crests/Armor. A lógica aceita a Armor no lugar da Water Crest em alguns checks debaixo d'água.", "Strong items in spheres 2 and 3, more HP at the start. Early game: at most 2 crests/Armor. The logic accepts the Armor instead of the Water Crest for some underwater checks."},
  {"Moderada: no mínimo 5 esferas, e nenhum item forte nas 2 primeiras. No início do jogo, no máximo 2 crests/Armor e 5 HP. Debaixo d'água, a lógica também aceita Time Crest, ou Armor com 10+ HP, no lugar da Water Crest.", "Moderate: at least 5 spheres, and no strong items in the first 2. Early game: at most 2 crests/Armor and 5 HP. Underwater, the logic also accepts the Time Crest, or the Armor with 10+ HP, instead of the Water Crest."},
  {"Itens fortes só a partir da esfera 4, 5 HPs a menos no jogo. No início do jogo, no máximo 1 crest/Armor e 2 HP. Debaixo d'água, a lógica também aceita Time Crest + Armor + 15 HP no trecho mais longo.", "Strong items only from sphere 4 on, 5 fewer HP in the game. Early game: at most 1 crest/Armor and 2 HP. Underwater, the logic also accepts Time Crest + Armor + 15 HP for the longest stretch."},
  {"Itens mais fortes sempre nas últimas esferas, com Time Crest (quando no jogo) e Fang no castelo final. De 2 a 4 itens, entre Air Crest, Time Crest, Tornado e Demon Fire, fora do jogo. A lógica pode exigir checks debaixo d'água sem Water Crest. Prevenção Anti-Softlock obrigatória.", "Strongest items always in the last spheres, with Time Crest (when in the game) and Fang in the final castle. 2 to 4 items among Air Crest, Time Crest, Tornado and Demon Fire are out of the game. The logic may require underwater checks without the Water Crest. Anti-Softlock Prevention required."},
};
static const char* const t_objetivos[4][2] = {
  {"5 Vellums", "5 Vellums"},
  {"All Bosses", "All Bosses"},
  {"All 4 Main Crests", "All 4 Main Crests"},
  {"All HP", "All HP"},
};
static const char* const t_objetivos_desc[4][2] = {
  {"O castelo do Phalanx aparece com os 5 Vellums.", "Phalanx's castle appears with the 5 Vellums."},
  {"O castelo aparece depois de vencer os 15 chefes: Somulo, Hippogriff 1 e 2, Arma 1, 2 e 3, Belth, Ovnunu, Flame Lord, Skulla, Flier 1 e 2, Holothurion, Crawler e Grewon. O Trio the Pago (minigame) não conta.", "The castle appears after beating the 15 bosses: Somulo, Hippogriff 1 and 2, Arma 1, 2 and 3, Belth, Ovnunu, Flame Lord, Skulla, Flier 1 and 2, Holothurion, Crawler and Grewon. Trio the Pago (a minigame) doesn't count."},
  {"O castelo aparece com as 4 crests de transformação: Earth, Air, Water e Time. Não disponível na dificuldade 5 (ela pode tirar Air e Time do jogo).", "The castle appears with the 4 transformation crests: Earth, Air, Water and Time. Not available on difficulty 5 (it may remove Air and Time from the game)."},
  {"O castelo aparece com todos os HPs do jogo (fora o do castelo). Na dificuldade 4 contam só os que sobraram.", "The castle appears with every HP in the game (except the one in the castle). On difficulty 4 only the remaining ones count."},
};
static const char* const t_extra[4][2] = {
  {"Prevenção Anti-Softlock", "Anti-Softlock Prevention"},
  {"Skip Somulo", "Skip Somulo"},
  {"Randomizar Crest inicial", "Randomize starting Crest"},
  {"Randomizar Head Butt", "Randomize Head Butt"},
};
static const char* const t_extra_desc[4][2] = {
  {"Patches de mapa contra softlock. Área 27: quem entrar sem a Earth Crest pode morrer pra sair. Dificuldade 5 sem Air Crest e sem Tornado: as áreas 29 e 38 ganham caminho pela Claw (inclusive o acesso ao Phalanx).", "Map patches against softlocks. Area 27: entering without the Earth Crest, you can die to get out. Difficulty 5 without Air Crest and Tornado: areas 29 and 38 get a path with the Claw (including the way to Phalanx)."},
  {"Pula a luta do Somulo na abertura (que é praticamente uma cutscene): o jogo começa na área 1, com o Somulo já vencido, e o item que ele soltaria aparece em cima do Firebrand.", "Skips the opening Somulo fight (it is basically a cutscene): the game starts in area 1 with Somulo already beaten, and the item he would drop appears on top of Firebrand."},
  {"O Firebrand começa com uma crest sorteada entre Fire Crest (o início original), Claw, Earth e Buster. Fora da Fire Crest, o tiro Fire vira o item Fire Crest, que entra na pool; com a Earth ele já começa transformado.", "Firebrand starts with a crest rolled among Fire Crest (the original start), Claw, Earth and Buster. Other than Fire Crest, the Fire shot becomes the Fire Crest item, which goes into the pool; with Earth he starts already transformed."},
  {"A cabeçada vira item: só sai com o talismã Skull EQUIPADO, em qualquer forma (as gárgulas Earth, Water e Air usam Cima + A). Sem a Skull nenhuma forma dá cabeçada, e o que pede cabeçada (estátuas que só ela quebra, Hippogriff 1 etc.) passa a depender da Skull.", "The head butt becomes an item: it only works with the Skull talisman EQUIPPED, in any form (the Earth, Water and Air gargoyles use Up + A). Without the Skull no form can head butt, and whatever needs it (statues only it breaks, Hippogriff 1, etc.) depends on the Skull."},
};
static const char* const t_pool[9][2] = {
  {"Crests", "Crests"},
  {"Vellum", "Vellum"},
  {"Potion", "Potion"},
  {"Talismã", "Talisman"},
  {"HP", "HP"},
  {"Refil HP", "HP Refill"},
  {"Moedas 20G", "20G Coins"},
  {"Insanity", "Insanity"},
  {"Rando", "Rando"},
};
enum { F_PRESET, F_DIFF, F_LEVEL, F_ACCESS, F_GOAL, F_STARTER, F_HEAD, F_SOMULO, F_ANTI, F_POOL, F_DENSITY, F_REMOVAL, F_HP, F_EARLY, F_SHOP, F_VALUE, F_PACE, F_PLACEMENT, F_PRIO_STRENGTH, F_PRIO, F_PROG, N_CAMPOS };      // campos da guia Avançado
static const char* const t_campo[21][2] = {
  {"Preset", "Preset"},
  {"Dificuldade", "Difficulty"},
  {"Nível da lógica", "Logic level"},
  {"Acessibilidade", "Accessibility"},
  {"Objetivo", "Goal"},
  {"Starter Crest", "Starter Crest"},
  {"Randomizar Head Butt", "Randomize Head Butt"},
  {"Skip Somulo", "Skip Somulo"},
  {"Anti-Softlock", "Anti-Softlock"},
  {"Pool de Itens", "Item Pool"},
  {"Densidade", "Density"},
  {"Remoção de itens", "Item removal"},
  {"HP disponível", "Available HP"},
  {"Filler no início", "Early filler items"},
  {"Shopsanity", "Shopsanity"},
  {"Valor", "Price"},
  {"Ritmo", "Pace"},
  {"Colocação", "Placement"},
  {"Intensidade", "Strength"},
  {"Prioridade por item", "Item priority"},
  {"Progressão", "Progression"},
};
static const char* const t_campo_desc[21][2] = {
  {"Pasta (Carregar): traz as opções desta guia de um arquivo .json. Disquete (Salvar): grava as opções marcadas agora num .json (o nome do arquivo vira o nome do preset, que entra na lista). Custom = as opções marcadas agora.", "Folder (Load): brings the options of this tab from a .json file. Disk (Save): writes the options selected now to a .json (the file name becomes the preset name, added to the list). Custom = the options selected now."},
  {"De 1 a 5: marca as opções abaixo como na dificuldade da guia Simples, menos o Nível da lógica e a Progressão, que são separados. Mexer em qualquer outra opção troca para Custom.", "1 to 5: sets the options below like the Simple tab difficulty, except Logic level and Progression, which are separate. Changing any other option switches to Custom."},
  {"Até onde a lógica pode exigir truques (o piso de cada caminho da lógica). 1 = só o básico; cada nível acima libera mais caminhos, como correr debaixo d'água sem a Water Crest. Independe da Dificuldade (ex.: Dificuldade 1 com Nível 5).", "How far the logic may require tricks (the floor of each logic path). 1 = basics only; each level above opens more paths, like running underwater without the Water Crest. Independent of Difficulty (e.g. Difficulty 1 with Level 5)."},
  {"All Stages: libera as fases 5 e 6 desde o início.\nVanilla: o jogo começa só com as 4 fases iniciais; as fases 5 e 6 (e o castelo) abrem depois de vencer Arma 1, Ovnunu, Flame Lord, Flier 1 e Arma 2, como no jogo original.\nRando: o gerador escolhe.", "All Stages: stages 5 and 6 are open from the start.\nVanilla: the game starts with only the first 4 stages; stages 5 and 6 (and the castle) open after beating Arma 1, Ovnunu, Flame Lord, Flier 1 and Arma 2, like the original game.\nRando: the generator picks."},
  {"O que libera o castelo do Phalanx.\nRando: o gerador escolhe ao gerar.", "What opens Phalanx's castle.\nRando: the generator picks when generating."},
  {"Vanilla: começa com o tiro Fire, como no jogo original.\nEarth, Buster ou Claw: começa com essa crest; o tiro Fire vira o item Fire Crest, que entra na pool.\nRando: o gerador escolhe.", "Vanilla: starts with the Fire shot, like the original game.\nEarth, Buster or Claw: starts with that crest; the Fire shot becomes the Fire Crest item, which goes into the pool.\nRando: the generator picks."},
  {"Não: a cabeçada é da forma normal, como no jogo original.\nSim: a cabeçada só sai com o talismã Skull equipado, em qualquer forma (gárgulas com Cima + A), e a Skull vira item de progressão (o Talismã fica preso na pool).\nRando: o gerador decide se randomiza ou não.", "No: the head butt belongs to the normal form, like the original game.\nYes: the head butt only works with the Skull talisman equipped, in any form (gargoyles with Up + A), and the Skull becomes a progression item (Talisman is locked in the pool).\nRando: the generator decides whether to randomize it."},
  {"Sim: pula a luta do Somulo na abertura; o jogo começa na área 1, com o Somulo já vencido e o item dele em cima do Firebrand.\nNão: começa no Coliseu, como no jogo original.", "Yes: skips the opening Somulo fight; the game starts in area 1 with Somulo already beaten and his item on top of Firebrand.\nNo: starts in the Colosseum, like the original game."},
  {"Sim: patches de mapa contra softlock (área 27; e, sem Air Crest e sem Tornado, caminho pela Claw nas áreas 29 e 38). Recomendado com remoção de itens.", "Yes: map patches against softlocks (area 27; and, without Air Crest and Tornado, a Claw path in areas 29 and 38). Recommended with item removal."},
  {"Quais itens entram no sorteio; o que ficar desmarcado continua no check original.\nRando: ao gerar, o gerador escolhe de 1 a 7 categorias.\nInsanity: potes, estátuas e quebráveis que hoje não têm item (em breve).\nCrests fixas na pool com crest inicial, remoção de itens ou objetivo All Bosses / All 4 Main Crests.", "Which items are shuffled; anything unchecked stays in its original check.\nRando: when generating, the generator picks 1 to 7 categories.\nInsanity: pots, statues and breakables that have no item today (coming soon).\nCrests are locked in the pool with a starting crest, item removal or the All Bosses / All 4 Main Crests goal."},
  {"Quanto MENOR a densidade, mais fácil e rápida é a seed. Quanto MAIOR a densidade, mais difícil e LENTA é a seed. (Decide onde caem os itens fortes e o HP; os truques ficam no Nível da lógica.)", "The LOWER the density, the easier and faster the seed. The HIGHER the density, the harder and SLOWER the seed. (It decides where strong items and HP land; tricks are in Logic level.)"},
  {"Quantos itens major saem do jogo, entre Air Crest, Time Crest, Tornado e Demon Fire (viram 20G ou Refil HP).\nRando: o gerador escolhe 2, 3 ou 4.", "How many major items leave the game, among Air Crest, Time Crest, Tornado and Demon Fire (they become 20G or HP Refill).\nRando: the generator picks 2, 3 or 4."},
  {"Sparse: de 6 a 10 HP no jogo todo.\nMedium: de 11 a 15 HP.\nFull: todos os 16 HP.\nRando: o gerador escolhe. Os HP que saem viram 20G ou Refil HP.", "Sparse: 6 to 10 HP in the whole game.\nMedium: 11 to 15 HP.\nFull: all 16 HP.\nRando: the generator picks. Removed HP become 20G or HP Refill."},
  {"Filler = itens de apoio (HP, Potion, Vellum, talismãs, Refil HP, moedas).\nAbra a lista e marque os itens: uma unidade de cada item marcado cai garantida no início do jogo (num dos checks que abrem sem precisar de nada), se ele estiver na pool. O HP respeita o limite de HP do começo que a Densidade define.", "Filler = support items (HP, Potion, Vellum, talismans, HP Refill, coins).\nOpen the list and check items: one of each checked item is guaranteed at the start of the game (in one of the checks open with nothing), if it is in the pool. HP follows the starting HP limit set by Density."},
  {"Sim: os 5 spells (Hold, Death, Shock, Imp, Shadow) e as 5 poções (Herb, Ginseng, Mercury, Sulfur, Elixir) começam trancados nas lojas e viram itens da pool, no lugar de 10 moedas de 20G. Achar um libera a compra dele nas lojas e já enche um Vellum ou frasco vazio, se tiver. Na loja, escolher um item ainda não achado só mostra um aviso do vendedor. Não entra na lógica (dinheiro dá pra juntar). As lojas do mapa ganham 1 item da pool à venda (no lugar vazio da lista), e 2 potes do mundo ficam vazios. O dinheiro passa a ir até 9999.\nNão: lojas como no jogo original.\nRando: sorteado pela seed.", "Yes: the 5 spells (Hold, Death, Shock, Imp, Shadow) and the 5 potions (Herb, Ginseng, Mercury, Sulfur, Elixir) start locked in the shops and become pool items, replacing 10 of the 20G coins. Finding one unlocks it in the shops and fills an empty Vellum or urn, if you have one. In a shop, picking an item not found yet only gets a warning from the shopkeeper. Not part of the logic (money can be farmed). The map shops also sell 1 pool item (in the empty spot of the list), and 2 pots in the world are left empty. Money now goes up to 9999.\nNo: shops like the original game.\nRando: drawn by the seed."},
  {"Preço do item da pool à venda nas lojas do mapa (só com o Shopsanity). Faixas: crests da Fire (Fire, Buster, Tornado, Claw, Demon Fire) e HP 500-1000; crests principais (Earth, Air, Water, Time) 750-2000; itens do objetivo 1000-2000; talismã 1000; Vellum, Potion, spells e poções 300; 20G e Refil HP 100.\nBarato / Moderado / Caro: o terço de baixo, do meio ou de cima da faixa.\nInsano: sempre o máximo.\nRando: um dos quatro, sorteado pela seed.", "Price of the pool item sold in the map shops (Shopsanity only). Ranges: Fire crests (Fire, Buster, Tornado, Claw, Demon Fire) and HP 500-1000; main crests (Earth, Air, Water, Time) 750-2000; goal items 1000-2000; talisman 1000; Vellum, Potion, spells and potions 300; 20G and HP Refill 100.\nCheap / Moderate / Expensive: the low, middle or high third of the range.\nInsane: always the maximum.\nRando: one of the four, drawn by the seed."},
  {"Quantos itens que abrem caminho (crests, Armor, Vellum) aparecem por esfera.\nLento: cada item-chave abre pouca coisa por vez: mais backtracking e mais esferas, sem empilhar os itens no fim.\nUniforme: o padrão.\nRápido: vários de uma vez; menos esferas.", "How many path-opening items (crests, Armor, Vellum) show up per sphere.\nSlow: each key item opens little at a time: more backtracking and more spheres, without piling items at the end.\nUniform: the default.\nFast: many at once; fewer spheres."},
  {"Onde cai o item-chave, o que abre a próxima parte do jogo.\nNeutra: em qualquer check que acabou de abrir.\nForçada: no check mais difícil de alcançar entre os que abriram (piso mais alto da lógica e, no empate, o que pede mais itens, HP ou chefes).\nLocal: na mesma fase do item-chave anterior, ou na mais perto.", "Where the key item lands, the one that opens the next part of the game.\nNeutral: in any check that just opened.\nForced: in the hardest-to-reach check among the ones that opened (highest logic floor and, on a tie, the one that needs more items, HP or bosses).\nLocal: in the same stage as the previous key item, or the closest one."},
  {"Força da Prioridade por item.\nModerada: puxa o item um pouco pra cedo ou pra tarde.\nForte: Cedo cai quase sempre na 1ª esfera possível; Tarde fica entre os últimos.", "Strength of Item priority.\nModerate: pulls the item a bit earlier or later.\nStrong: Early almost always lands in the first possible sphere; Late stays among the last."},
  {"Clique no item para trocar: Padrão, Cedo, Tarde (botão direito volta).\nCedo: tende a cair nas primeiras esferas. Tarde: nas últimas.\nA lógica sempre vence: um item Tarde que é o único jeito de seguir cai cedo mesmo assim, e com Densidade alta os itens fortes não caem cedo. A Fire Crest só está na pool com Starter Crest diferente de Vanilla.", "Click the item to switch: Default, Early, Late (right click goes back).\nEarly: tends to land in the first spheres. Late: in the last ones.\nThe logic always wins: a Late item that is the only way forward still lands early, and with high Density strong items never land early. The Fire Crest is only in the pool with a Starter Crest other than Vanilla."},
  {"Como os itens se espalham pelas esferas (as \"rodadas\" do spoiler: o que dá pra pegar com o que já se tem). Não mexe na Dificuldade: a lógica e as regras da Densidade continuam valendo por cima destas opções.", "How items spread over the spheres (the spoiler \"rounds\": what you can get with what you already have). It does not touch Difficulty: the logic and the Density rules still apply on top of these options."},
};
enum { V_ALL, V_BUSTER, V_CLAW, V_CUSTOM, V_DEFAULT, V_EARLY, V_EARTH, V_FAST, V_FORCED, V_FULL, V_LATE, V_LOCAL, V_MEDIUM, V_MODERATE, V_NEUTRAL, V_NO, V_NONE, V_RANDO, V_SLOW, V_SPARSE, V_STRONG, V_UNIFORM, V_VANILLA, V_YES };
static const char* const t_valor[24][2] = {
  {"All Stages", "All Stages"},
  {"Buster", "Buster"},
  {"Claw", "Claw"},
  {"Custom", "Custom"},
  {"Padrão", "Default"},
  {"Cedo", "Early"},
  {"Earth", "Earth"},
  {"Rápido", "Fast"},
  {"Forçada", "Forced"},
  {"Full", "Full"},
  {"Tarde", "Late"},
  {"Local", "Local"},
  {"Medium", "Medium"},
  {"Moderada", "Moderate"},
  {"Neutra", "Neutral"},
  {"Não", "No"},
  {"Nenhuma", "None"},
  {"Rando", "Rando"},
  {"Lento", "Slow"},
  {"Sparse", "Sparse"},
  {"Forte", "Strong"},
  {"Uniforme", "Uniform"},
  {"Vanilla", "Vanilla"},
  {"Sim", "Yes"},
};
static const char* const t_preco[4][2] = {
  {"Barato", "Cheap"},
  {"Moderado", "Moderate"},
  {"Caro", "Expensive"},
  {"Insano", "Insane"},
};
