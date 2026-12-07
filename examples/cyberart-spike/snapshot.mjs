// SPDX-License-Identifier: GPL-3.0-only
export function validSnapshot(sample, epoch, sequence) {
  const integer = (value, min, max) => Number.isSafeInteger(value) && value >= min && value <= max;
  return sample?.version === 1 && sample.epoch === epoch &&
    integer(sample.sequence, sequence + 1, Number.MAX_SAFE_INTEGER) &&
    integer(sample.phase, 0, 0x3fffff) &&
    typeof sample.playing === 'boolean' && typeof sample.drop === 'boolean' &&
    (sample.bpm === null || integer(sample.bpm, 40, 240)) &&
    (sample.section === null || integer(sample.section, 0, 15));
}
