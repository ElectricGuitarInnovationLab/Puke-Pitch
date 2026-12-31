# Puke Pitch controls

## Pitch

Select **Pitch** in your DAW’s plugin automation list to control the main knob from −24 to +24 semitones. With **Whole semitones** on (default), the plugin rounds each value to the nearest semitone. Turn it off for fractional shifts in steps of 0.01 semitone.

## Buffer

Buffer sets how much recent audio the pitch shifter can use to match waveforms when it joins two sections of sound. A longer buffer gives it more room to match low notes and lets it make fewer joins. A shorter buffer reduces the latency reported to your DAW.

| Buffer | Reported latency | When to try it |
| --- | --- | --- |
| 20 ms | 11 ms | Standard guitar tuning and live playing |
| 30 ms (default) | 16 ms | Bass, low tunings and general use |
| 40 ms | 21 ms | Sustained low notes or chords that sound uneven |
| 60 ms | 31 ms | When you want the fewest joins |

The shifter keeps at least 2 ms of delay, leaving 18 ms of usable range at the 20 ms setting. A full cycle of a guitar’s low E takes about 12 ms. On bass, low E takes about 24 ms, so the 30 ms buffer gives the shifter room to match a full cycle.

The plugin reports the average of the minimum delay and the buffer setting. When it detects a pick attack, it brings the delay back toward 2 ms. That’s why switching from 30 to 20 ms may feel like a smaller change than the 5 ms difference suggests. Your audio interface and DAW add their own latency.

## Mix

Mix blends the original signal (dry) with the processed signal (wet).

- **100% (default)** gives you the processed sound. Use this for virtual retuning.
- **50%** gives both signals equal weight. Try an octave up for a doubled sound or a small pitch change for a chorus effect.
- **0%** gives you the original pitch.

The plugin delays the dry signal by about 2 ms to line it up with the shifted pick attacks. As a note sustains, the shifted signal’s delay varies. At intermediate Mix settings, you may hear beating or a change in tone as the two signals overlap.

## Preserve highs

Preserve highs lets you keep the original treble even at 100% Mix. Choose a crossover frequency to blend the shifted lows with the original highs. At 3 kHz, you hear mostly shifted sound below 3 kHz and mostly original sound above it. The transition is gradual. Lowering the frequency preserves more of the original sound.

**Off (default)** shifts the entire signal together. This keeps the harmonics in tune with the shifted note and gives a downshifted guitar the darker sound of a lower tuning.

If a large downward shift dulls the pick attack, try **5 kHz**. Preserving the highs can bring back pick definition and string squeak. It also keeps some musical harmonics at their original pitches, which can make a sustained chord sound slightly out of tune. Play a muted riff and then let a chord ring out. If the chord sounds rough, raise the crossover frequency or switch Preserve highs off.
