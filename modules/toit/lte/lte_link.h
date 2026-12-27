/* SPDX-License-Identifier: Apache-2.0
 *
 * The nRF9160's LTE link for net.open (ztoit#76), called by the fork's
 * src/resources/ztoit.cc. No call blocks: poll lte_link_state.
 */
#ifndef ZTOIT_LTE_LINK_H_
#define ZTOIT_LTE_LINK_H_

#ifdef __cplusplus
extern "C" {
#endif

/* The fork's system/extensions/zephyr/network.toit names these values too. */
enum lte_state {
	LTE_STATE_DOWN = 0,
	LTE_STATE_SEARCHING = 1,
	LTE_STATE_UP = 2,     /* registered, with an address; the clock is set if the network gave the time */
	LTE_STATE_NO_SIM = 3, /* none, or one the modem cannot use */
	LTE_STATE_DENIED = 4, /* a network refused; the modem keeps looking */
	LTE_STATE_FAULT = 5,  /* the modem or its library did not start; up tries again */
	/* Too many resets without AT+CFUN=0: the modem joins no network for 30 minutes,
	 * counted only while it has power. Not final: it may still register. */
	LTE_STATE_RESET_LOOP = 6,
};

void lte_link_up(void);
void lte_link_down(void);
int lte_link_state(void);

#ifdef __cplusplus
}
#endif

#endif
