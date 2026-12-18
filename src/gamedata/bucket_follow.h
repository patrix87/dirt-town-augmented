// bucket_follow.h - a cab camera that does not follow the bucket, whatever the game's option for it says.
// The view in a cab follows the game's camera while the player looks around. Following the bucket, that camera would
// move just when the player works the bucket with the same stick. It is one setting for all machines. The large
// loader's half turn to its bucket is another thing, in the game's code, and stays.
#pragma once

namespace dtvr::gamedata {

// Before the game reads its settings.
void leaveBucketAlone();

}  // namespace dtvr::gamedata
