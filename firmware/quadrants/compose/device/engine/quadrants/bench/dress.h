/* SPDX-License-Identifier: MIT
 * How the newer rigs are dressed: each sound's own strip, the drums on the four lanes, the pauses, who answers and how. */
static void kit_(rig *g, int a, int b, int c, int d) { g->dl[0] = a; g->dl[1] = b; g->dl[2] = c; g->dl[3] = d; }
static void time_(rig *g, float pause, float ghost, float late, float turn) { g->tm[0] = pause; g->tm[1] = ghost; g->tm[2] = late; g->tm[3] = turn; }
static void dress(int id, rig *g)
{
	float (*s)[9] = g->st;
	enum { LEV, LOW_, BRI, AMT, COL, SE, SR_, A_, B_ };
	switch (id) {
	case 33: kit_(g, 9, 12, 25, 11); s[0][SE] = 0.7f; break;
	case 34: kit_(g, 3, 15, 25, 32); s[1][LEV] = 0.30f; s[2][BRI] = 0.86f; s[1][LOW_] = 0.4f; s[1][SR_] = 0.9f; break;
	case 41: kit_(g, 3, 15, 25, 32); s[1][LEV] = 0.40f; s[1][LOW_] = 0.4f; s[2][LEV] = 0.36f; s[2][BRI] = 0.80f; s[1][SR_] = 0.9f; break;
	case 35: s[1][LEV] = 0.50f; break;
	case 36: s[1][LEV] = 0.5f; s[0][BRI] = 0.8f; break;
	case 37: s[1][SE] = 0.1f; s[1][SR_] = 0.25f; break;
	case 38: g->tm[2] = 0.5f; s[1][LEV] = 0.45f; break;
	case 39: case 40: s[1][SE] = 0.1f; s[1][SR_] = 0.3f; break;
	case 50: kit_(g, 4, 20, 28, 21); break;
	case 51: kit_(g, 5, 20, 28, 27); s[1][SE] = 0.1f; break;
	case 52: kit_(g, 1, 16, 28, 27); s[1][LEV] = 0.4f; break;
	case 53: kit_(g, 1, 20, 30, 33); break;
	case 69: /* harbor lights */ kit_(g, 4, 21, 28, 36); time_(g, 0.40f, 0.30f, 0.50f, 0.40f); s[1][LEV] = 0.42f; s[1][BRI] = 0.72f; s[2][SE] = 0.35f; s[2][SR_] = 0.55f; s[3][SR_] = 0.6f; s[3][AMT] = 0; g->oc[1] = 0; break;
	case 70: /* two notebooks: the bass loudest and clearest, the flute far off, the drums a little dull */ kit_(g, 3, 15, 25, 32); time_(g, 0.10f, 0.15f, 0, 0); s[0][LEV] = 0.56f; s[1][LEV] = 0.37f; s[1][LOW_] = 0.45f; s[1][SR_] = 1.0f; s[1][SE] = 0.8f; s[2][LEV] = 0.36f; s[2][BRI] = 0.78f; s[0][SE] = 0; s[0][SR_] = 0.12f; s[2][SE] = 0.25f; s[2][SR_] = 0.35f; break;
	case 71: /* slow glass */ time_(g, 0.45f, 0, 0.3f, 0); s[1][LEV] = 0.46f; s[3][A_] = 0.55f; s[3][B_] = 0.35f; s[2][SR_] = 0.8f; s[2][LEV] = 0.8f; break;
	case 72: /* last bus */ kit_(g, 5, 20, 29, 37); time_(g, 0.35f, 0.25f, 0.6f, 0); s[1][SE] = 0; s[1][SR_] = 0.15f; s[2][SR_] = 0.6f; s[0][SE] = 0.7f; s[0][LEV] = 0.62f; s[2][LEV] = 0.48f; break;
	case 73: /* tide table: their own chords */ kit_(g, 4, 22, 28, 27); time_(g, 0.25f, 0.20f, 0, 0.3f); s[1][SE] = 0.05f; s[1][SR_] = 0.2f; s[3][A_] = 0.5f; s[3][B_] = 0.3f; s[2][SE] = 0.3f; break;
	case 74: /* a kind of radio */ kit_(g, 9, 12, 26, 11); time_(g, 0.40f, 0.35f, 0, 0.5f); g->ak = 1; s[0][BRI] = 0.74f; s[1][BRI] = 0.66f; s[2][LEV] = 0.45f; s[2][BRI] = 0.85f; s[3][A_] = 0.4f; break;
	case 76: kit_(g, 5, 22, 29, 37); time_(g, 0.45f, 0.25f, 0.5f, 0); s[3][AMT] = 0; s[2][SR_] = 0.6f; break;
	case 77: kit_(g, 6, 17, 26, 27); time_(g, 0.35f, 0.30f, 0.3f, 0.3f); s[1][LEV] = 0.58f; s[2][SE] = 0.4f; break;
	case 78: kit_(g, 4, 21, 30, 36); time_(g, 0.40f, 0.25f, 0, 0.4f); s[0][SE] = 0; s[0][SR_] = 0.12f; s[2][SE] = 0.5f; s[2][SR_] = 0.8f; break;
	case 79: kit_(g, 5, 23, 28, 38); time_(g, 0.40f, 0.20f, 0.5f, 0); s[0][SE] = 0.7f; s[1][LEV] = 0.52f; s[2][SR_] = 0.8f; break;
	case 80: kit_(g, 3, 19, 28, 27); g->ak = 3; time_(g, 0.35f, 0.40f, 0.2f, 0.3f); s[1][SE] = 0; s[1][SR_] = 0.15f; break;
	case 81: kit_(g, 5, 20, 29, 37); time_(g, 0.45f, 0.20f, 0.3f, 0); s[1][LEV] = 0.56f; s[1][SR_] = 0.8f; break;
	case 82: kit_(g, 1, 22, 31, 24); time_(g, 0.35f, 0.35f, 0.3f, 0.3f); s[0][SE] = 0; s[0][SR_] = 0.12f; g->ak = 1; break;
	case 83: kit_(g, 5, 21, 28, 37); time_(g, 0.35f, 0.20f, 0.3f, 0); g->ak = 4; s[1][LEV] = 0.42f; break;
	case 84: kit_(g, 7, 16, 26, 35); time_(g, 0.40f, 0.30f, 0, 0.4f); break;
	case 85: kit_(g, 9, 18, 25, 11); time_(g, 0.40f, 0.35f, 0, 0.5f); g->ak = 1; s[1][LEV] = 0.48f; s[2][BRI] = 0.85f; break;
	case 86: kit_(g, 8, 20, 31, 39); time_(g, 0.35f, 0.30f, 0.4f, 0.3f); g->ak = 2; s[1][LEV] = 0.36f; break;
	case 87: kit_(g, 5, 0, 29, 34); time_(g, 0.45f, 0, 0.3f, 0); s[3][A_] = 0.6f; s[3][B_] = 0.6f; break;
	case 92: s[0][SE] = 0.6f; break;
	/* the ones in key */
	case 96: /* quiet upstairs */ kit_(g, 4, 20, 28, 21); time_(g, 0.45f, 0.35f, 0.5f, 0); s[1][SE] = 0; s[1][SR_] = 0.15f; s[1][LEV] = 0.50f; s[2][SR_] = 0.55f; break;
	case 97: /* loom */ kit_(g, 5, 22, 29, 32); time_(g, 0.40f, 0.20f, 0, 0.3f); s[1][LEV] = 0.55f; s[1][SR_] = 0.7f; break;
	case 98: /* basement organ */ kit_(g, 6, 17, 26, 27); time_(g, 0.35f, 0.30f, 0.5f, 0); s[0][SE] = 0.9f; s[1][SE] = 0; s[1][SR_] = 0.12f; s[2][SE] = 0.45f; g->ev[0][2] = 0.5f; g->ev[0][3] = 0.10f; g->ev[0][4] = 0.16f; break;
	case 99: /* paper lanterns */ kit_(g, 5, 22, 30, 27); time_(g, 0.60f, 0.10f, 0, 0); g->ev[0][4] = 1.3f; g->ev[1][4] = 1.6f; g->ev[1][3] = 0.8f; g->ak = 3; s[1][LEV] = 0.48f; s[2][SR_] = 0.8f; break;
	case 100: /* late ferry */ g->ev[0][3] = 0.7f; g->ev[0][4] = 1.2f; kit_(g, 3, 16, 29, 32); time_(g, 0.55f, 0.25f, 0.4f, 0); s[1][LEV] = 0.46f; s[2][BRI] = 0.86f; break;
	case 101: /* snow on the wire */ kit_(g, 5, 16, 20, 14); time_(g, 0.60f, 0.10f, 0, 0.3f); g->ak = 2; s[1][LEV] = 0.42f; s[1][SR_] = 0.7f; s[2][SR_] = 0.7f; break;
	case 102: /* the long pew */ time_(g, 0.55f, 0, 0.4f, 0); s[1][LEV] = 0.75f; s[1][SR_] = 0.8f; s[3][A_] = 0.95f; s[3][B_] = 0.45f; break;
	case 103: /* cut paper */ kit_(g, 5, 18, 31, 38); time_(g, 0.35f, 0.30f, 0, 0.4f); g->ak = 1; s[1][LEV] = 0.60f; break;
	case 88: kit_(g, 8, 23, 33, 12); time_(g, 0.40f, 0.30f, 0.3f, 0.3f); s[1][LEV] = 0.52f; s[1][SR_] = 0.9f; s[2][BRI] = 0.8f; break;
	}
	{ static const float RL_[6] = {0.80f, 0.52f, 0.82f, 0.75f, 0.62f, 0.72f}; if (id >= 69 && id < 75) g->room = RL_[id - 69]; }
	if (id == 72) { g->ck[2] = 1; s[2][AMT] = 0.25f; s[2][COL] = 0.55f; }
	if (id == 69) { g->ck[0] = 6; s[0][AMT] = 0.28f; s[0][COL] = 0.25f; }
}
