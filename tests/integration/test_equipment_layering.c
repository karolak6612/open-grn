#include "../common/test_common.h"

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <granny.dll path>\n", argv[0]);
    return 1;
  }

  const char *heroModel = "GRN_assets/ZOMBIE.grn";

  GrannyApi api;
  if (!LoadGrannyApi(argv[1], &api)) return 1;

  printf("=== Equipment Layering & Attachments Oracle Test ===\n");

  uint32_t fileCookie = 0;
  int rc = OpenGrannySession(&api, &fileCookie);
  printf("OpenVersion: rc=%d\n", rc);

  /* Load Base Character Model */
  uint32_t charModel[2] = {0, 0};
  rc = api.OpenModel(fileCookie, heroModel, charModel);
  printf("OpenModel(Hero): rc=%d\n", rc);

  /* Load Armor / Weapon Model */
  uint32_t itemModel[2] = {0, 0};
  rc = api.OpenModel(fileCookie, heroModel, itemModel);
  printf("OpenModel(Item): rc=%d\n", rc);

  if (charModel[1] != 0 && itemModel[1] != 0) {
    uint32_t charSeq[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, charModel[1], charSeq);
    printf("OpenSequence(Hero): rc=%d\n", rc);

    uint32_t armorSeq[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, itemModel[1], armorSeq);
    printf("OpenSequence(Armor): rc=%d\n", rc);

    uint32_t weaponSeq[2] = {0, 0};
    rc = api.OpenSequence(fileCookie, itemModel[1], weaponSeq);
    printf("OpenSequence(Weapon): rc=%d\n", rc);

    if (charSeq[1] != 0 && armorSeq[1] != 0 && weaponSeq[1] != 0) {
      /* Test 1: Wear Armor Piece (ModelWearSequence) */
      rc = api.WearSequence(fileCookie, charSeq[1], fileCookie, armorSeq[1]);
      printf("WearSequence(Armor): rc=%d\n", rc);

      /* Test 2: Attach Weapon onto Hardpoint Bone (Bip01_R_Hand) */
      int weaponBoneIdx = 0;
      api.GetBoneIndexFromName(fileCookie, charModel[1], "Bip01_R_Hand", &weaponBoneIdx);
      if (weaponBoneIdx < 0) weaponBoneIdx = 0;

      rc = api.AttachSequence(fileCookie, weaponSeq[1], 0, fileCookie, charSeq[1], weaponBoneIdx, 0, 0);
      printf("AttachSequence(Weapon on bone %d): rc=%d\n", weaponBoneIdx, rc);

      /* Test 3: Advance simulation clock with attached and worn equipment */
      for (int i = 0; i < 3; ++i) {
        rc = api.AdvanceTime(fileCookie, 0.033333);
        printf("AdvanceTime step %d: rc=%d\n", i, rc);
      }

      /* Test 4: Detach Weapon */
      rc = api.DetachSequence(fileCookie, weaponSeq[1]);
      printf("DetachSequence(Weapon): rc=%d\n", rc);

      /* Test 5: Stop Wearing Armor */
      rc = api.StopWearingSequence(fileCookie, charSeq[1]);
      printf("StopWearingSequence(Armor): rc=%d\n", rc);

      api.CloseSequence(fileCookie, weaponSeq[1]);
      api.CloseSequence(fileCookie, armorSeq[1]);
      api.CloseSequence(fileCookie, charSeq[1]);
    }

    api.CloseModel(fileCookie, itemModel[1]);
    api.CloseModel(fileCookie, charModel[1]);
  }

  api.Close(fileCookie);
  FreeGrannyApi(&api);
  return 0;
}