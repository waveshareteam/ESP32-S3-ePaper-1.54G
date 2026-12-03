#ifndef BOARD_CFG_H
#define BOARD_CFG_H

const char board_cfg_data[] =
  "Board: S3_ePaper_1_69\n"
  "i2c: {sda: 18, scl: 17}\n"
  "i2s: {bclk: 42, ws: 45, dout: 41, din: 40, mclk: 39}\n"
  "out: {codec: ES8311, pa: 46, use_mclk: 1, pa_gain: 6}\n"
  "in: {codec: ES7210}\n"
  ;
const char *board_cfg_start = board_cfg_data;
const char *board_cfg_end = board_cfg_data + sizeof(board_cfg_data) - 1;

#endif
