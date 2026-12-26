#!/usr/bin/env python3
"""Check that the cursor stays on the same setting in the channel 4 menu.

Compiles the menu list code of APP_CLK.ino with stub getters and checks, for all DAC modes:
- "DAC: mode" is always in the same row, so turning through the modes doesn't jump
- LFO, ENV, NOISE: parameter and CV page have the same rows

    python3 menu_layout.py ../../soft/t_u_REV/APP_CLK.ino
"""
import re
import subprocess
import sys
import tempfile

HARNESS = r"""
#include <cstdint>
#include <cstdio>
%(enums)s
struct Channel {
  int menu_page_ = PARAMETERS, num_enabled_settings_ = 0;
  DACMODE dac = DACMODE::BINARY;
  int env = 0, sync = 0, seq_playmode = 0;
  ChannelSetting enabled_settings_[CHANNEL_SETTING_LAST];
  CLOCKMODE get_mode() const { return CLOCKMODE::DAC; }
  bool is_dac_channel() const { return true; }
  DACMODE dac_mode() const { return dac; }
  uint8_t env_type() const { return env; }
  uint8_t lfo_sync() const { return sync; }
  int get_cv_playmode() const { return seq_playmode; }
  int get_sequence() const { return 0; }
  int get_clock_source() const { return 0; }
%(functions)s
};

static const char *const kNames[] = { %(names)s };
static int failures = 0;

// the parameter that a row of the CV page belongs to
static ChannelSetting Parameter(ChannelSetting s) {
  switch (s) {
    case CHANNEL_SETTING_DAC_MODE_CV_SOURCE: return CHANNEL_SETTING_DAC_MODE;
    case CHANNEL_SETTING_DAC_RANGE_CV_SOURCE: return CHANNEL_SETTING_DAC_RANGE;
    case CHANNEL_SETTING_DAC_OFFSET_CV_SOURCE: return CHANNEL_SETTING_DAC_OFFSET;
    case CHANNEL_SETTING_LFO_RATE_CV_SOURCE: return CHANNEL_SETTING_LFO_RATE;
    case CHANNEL_SETTING_LFO_SHAPE_CV_SOURCE: return CHANNEL_SETTING_LFO_SHAPE;
    case CHANNEL_SETTING_MULT_CV_SOURCE: return CHANNEL_SETTING_MULT;
    case CHANNEL_SETTING_SWING_CV_SOURCE: return CHANNEL_SETTING_SWING;
    case CHANNEL_SETTING_ENV_ATTACK_CV_SOURCE: return CHANNEL_SETTING_ENV_ATTACK;
    case CHANNEL_SETTING_ENV_DECAY_CV_SOURCE: return CHANNEL_SETTING_ENV_DECAY;
    case CHANNEL_SETTING_ENV_SUSTAIN_CV_SOURCE: return CHANNEL_SETTING_ENV_SUSTAIN;
    case CHANNEL_SETTING_ENV_RELEASE_CV_SOURCE: return CHANNEL_SETTING_ENV_RELEASE;
    default: return s;
  }
}

static void Fail(const Channel &c, const char *what, int row) {
  printf("FAIL DAC mode %%d, env %%d, sync %%d, page %%d: %%s, row %%d\n", (int)c.dac, c.env, c.sync, c.menu_page_, what, row);
  ++failures;
}

int main() {
  for (int dac = 0; dac < (int)DACMODE::LAST; ++dac)
    for (int env = 0; env < ENV_TYPE_LAST; ++env)
      for (int sync = 0; sync < 2; ++sync) {
        Channel page[2];
        for (int p = 0; p < 2; ++p) {
          Channel &c = page[p];
          c.dac = (DACMODE)dac; c.env = env; c.sync = sync;
          c.menu_page_ = p ? CV_SOURCES : PARAMETERS;
          c.update_enabled_settings();
          if (Parameter(c.enabled_settings_[1]) != CHANNEL_SETTING_DAC_MODE) Fail(c, "DAC mode is not in row 1", 1);
        }
        if (!page[0].is_modulation_mode()) continue;
        if (page[0].num_enabled_settings_ != page[1].num_enabled_settings_)
          Fail(page[1], "CV page has a different length", page[1].num_enabled_settings_);
        else
          for (int i = 0; i < page[0].num_enabled_settings_; ++i)
            if (Parameter(page[1].enabled_settings_[i]) != page[0].enabled_settings_[i])
              Fail(page[1], kNames[page[1].enabled_settings_[i]], i);
      }
  printf(failures ? "FAILED\n" : "ALL PASSED\n");
  return failures != 0;
}
"""


def grab(text, pattern):
    match = re.search(pattern, text, re.S | re.M)
    assert match, pattern
    return match[0]


source = open(sys.argv[1], encoding="utf-8").read()
enums = [grab(source, rf"^enum (?:class )?{n}\b[^{{]*\{{.*?^\}};") for n in
         ("ChannelSetting", "ChannelTriggerSource", "CLOCKMODE", "DACMODE", "LFO_SYNC_MODES", "ENV_TYPES", "CV_SEQ_MODES", "MENUPAGES")]
functions = [grab(source, rf"^  {re.escape(n)}\(.*?^  \}}") for n in
             ("bool is_modulation_mode", "ChannelSetting *modulation_settings", "void update_enabled_settings")]
names = re.findall(r"^\s*(CHANNEL_SETTING_\w+)", enums[0], re.M)
code = HARNESS % {"enums": "\n".join(enums), "functions": "\n".join(functions), "names": ", ".join(f'"{n}"' for n in names)}

with tempfile.TemporaryDirectory() as folder:
    with open(folder + "/menu.cpp", "w", encoding="utf-8") as f:
        f.write(code)
    subprocess.run(["c++", "-std=c++14", "-w", folder + "/menu.cpp", "-o", folder + "/menu"], check=True)
    sys.exit(subprocess.run([folder + "/menu"]).returncode)
