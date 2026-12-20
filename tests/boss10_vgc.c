/* Boss 10 VGC, sans progression ni accès aux fichiers Epsilon. */
#include <eadk.h>
#include "core/dex.h"
#include "core/rng.h"
#ifdef PR_BOSS_STORAGE_AUDIT
#include "core/save.h"
#include "platform/storage.h"
#endif
#include "data.h"
#include "game/fight.h"
#include "game/trainer.h"
#include "platform/app.h"

const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "PR Boss 10";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;

int main(void) {
  static const uint16_t picks[] = {
    SPECIES_VENUSAUR, SPECIES_CHARIZARD, SPECIES_BLASTOISE,
    SPECIES_SWAMPERT, SPECIES_SCEPTILE, SPECIES_BLAZIKEN,
  };
  static Battle battle;
  static Trainer boss;
  uint32_t rng = 583280u;
  Team draft = {0}, mine, theirs;
  app_begin();
  dex.anim = 1;
#ifdef PR_BOSS_STORAGE_AUDIT
  /* Exercise both high-level persistence paths in the desktop fixture. */
  static Run test_run;
  uint32_t len = 42;
  dex.achievements = 1;
  if (eadk_storage_read(DEX_FILE, &len) || len || dex_save() || save_write(&test_run, NULL))
    return 2;
  dex.achievements = 0;
#endif
  for (unsigned i = 0; i < sizeof picks / sizeof *picks; i++)
    draft.mon[draft.count++] = trainer_build(picks[i], 0, 3, false, &rng);
  mine = draft;
  mine.count = 4;
  trainer_make(&boss, 10, &draft, &rng);
  trainer_bring(&boss, &draft, 4, &theirs);
  if (theirs.count < 2) { app_end(); return 1; }
  /* Le 10e combat est celui où la Méga-Évolution devient disponible. */
  mine.mon[1].item = species_stone(mine.mon[1].species);
  battle_start_ex(&battle, &mine, &theirs, boss.name, rng_next(&rng), true, boss.mega, true);
  battle.foe_skill = boss.skill;
  (void)fight_run(&battle, &boss, 10);
  return app_end();
}
