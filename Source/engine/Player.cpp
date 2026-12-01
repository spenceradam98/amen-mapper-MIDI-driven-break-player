#include "Player.h"

namespace amen
{

void Player::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    clock = 0.0;
    expected = 0.0;
    running = false;
    held = 0;
    heldKeys.fill (false);
    thruMap.fill (-1);
    pendingCount = 0;
    lastStep = -1;
    perform = {};
}

void Player::setSettings (const Settings& s)
{
    const bool restart = s.runMode != cfg.runMode || (s.runMode == RunMode::Internal && s.internalPlay && ! cfg.internalPlay);
    cfg = s;
    if (restart) { clock = 0.0; expected = 0.0; needFlush = true; }
}

void Player::addPending (double endPpq, int note, int ch)
{
    if (pendingCount < (int) pending.size())
        pending[(size_t) pendingCount++] = { endPpq, (uint8_t) note, (uint8_t) ch };
}

} // namespace amen
