#pragma once
/* ADSP-214xx HRM, Tables A-115 and A-116. */
enum {
    SPIEN = 1u << 14, CLKPL = 1u << 11, CPHASE = 1u << 10,
    MSBF = 1u << 9, ISSEN = 16, SENDZ = 4, TIMOD2 = 2,
    TXFLSH = 1u << 18, RXFLSH = 1u << 19,
    SPIDEN = 1, SPIRCV = 2, FIFOFLSH = 128, DPI_PB05 = 16
};
