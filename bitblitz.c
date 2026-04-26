#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef uint64_t bitboard;

#ifdef _MSC_VER
#include <intrin.h>
#define set_bit(bb, sq) ((bb) |= (1ULL << (sq)))
#define get_bit(bb, sq) ((bb) & (1ULL << (sq)))
#define pop_bit(bb, sq) ((bb) &= ~(1ULL << (sq)))

static inline int lsb_bit(uint64_t bb) {
    unsigned long index;
    _BitScanForward64(&index, bb);
    return (int)index;
}

static inline int cnt_bit(uint64_t bb) {
    return (int)__popcnt64(bb);
}
#else
#define set_bit(bb, sq) ((bb) |= (1ULL << (sq)))
#define get_bit(bb, sq) ((bb) & (1ULL << (sq)))
#define pop_bit(bb, sq) ((bb) &= ~(1ULL << (sq)))
#define cnt_bit(bb) __builtin_popcountll(bb)
#define lsb_bit(bb) __builtin_ctzll(bb)
#endif

enum { WHITE, BLACK, BOTH };
enum { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };
enum { WK = 1, WQ = 2, BK = 4, BQ = 8 };
enum { NO_SQ = 64 };
enum {
    A1, B1, C1, D1, E1, F1, G1, H1,
    A2, B2, C2, D2, E2, F2, G2, H2,
    A3, B3, C3, D3, E3, F3, G3, H3,
    A4, B4, C4, D4, E4, F4, G4, H4,
    A5, B5, C5, D5, E5, F5, G5, H5,
    A6, B6, C6, D6, E6, F6, G6, H6,
    A7, B7, C7, D7, E7, F7, G7, H7,
    A8, B8, C8, D8, E8, F8, G8, H8
};

/* --- 2. DATA STRUCTURES --- */
typedef uint32_t move;
#define encode_move(f, t, p, c, pr, d, e, ca) \
    ((f) | ((t) << 6) | ((p) << 12) | ((c) << 15) | ((pr) << 18) | ((d) << 21) | ((e) << 22) | ((ca) << 23))
#define m_from(m) ((m) & 0x3f)
#define m_to(m) (((m) >> 6) & 0x3f)
#define m_piece(m) (((m) >> 12) & 7)
#define m_cap(m) (((m) >> 15) & 7)
#define m_prom(m) (((m) >> 18) & 7)
#define m_dbl(m) (((m) >> 21) & 1)
#define m_ep(m) (((m) >> 22) & 1)
#define m_cast(m) (((m) >> 23) & 1)

typedef struct { move moves[256]; int count; } move_list;
void add_move(move_list *list, move m) { list->moves[list->count++] = m; }

typedef struct { uint64_t hash; int ep, castling, clock; } undo;
typedef struct { 
    bitboard bb[12], occ[3]; 
    int side, ep, castling, clock, ply; 
    uint64_t hash; 
    undo history[2048]; 
    int h_ply;
} board;

/* --- 3. ATTACK TABLES & MAGICS --- */
bitboard pawn_atk[2][64], knight_atk[64], king_atk[64];
bitboard bishop_mask[64], rook_mask[64];
bitboard bishop_table[64][512], rook_table[64][4096];

const uint64_t bishop_magics[64] = {
    0x40040822862081ULL, 0x40810a4108000ULL, 0x200800840042001ULL, 0x401600c802450041ULL, 0x100804408100102ULL, 0x100020100040ULL, 0x404020011000ULL, 0x11001100010ULL,
    0x8000804400010ULL, 0x1000102001001ULL, 0x40100400100ULL, 0x4410450820400ULL, 0x4040020110002ULL, 0x8000c010c08ULL, 0x100808202040ULL, 0x1020110001100ULL,
    0x20202010002ULL, 0x401002002000ULL, 0x4000401000101ULL, 0x100102000040101ULL, 0x801000c01000ULL, 0x1000400121200ULL, 0x40210200204ULL, 0x11101000010ULL,
    0x200100808002ULL, 0x2010100002ULL, 0x204403011000ULL, 0x1000800410040042ULL, 0x4101020000102ULL, 0x1001001000ULL, 0x100204010100402ULL, 0x4010020001ULL,
    0x4002001101ULL, 0x400404008104ULL, 0x808020200040ULL, 0x41000105001100ULL, 0x1001010040101002ULL, 0x10010200004ULL, 0x4004010000102ULL, 0x4010020004011ULL,
    0x204104082001ULL, 0x100200002000ULL, 0x8101001000ULL, 0x400100004010ULL, 0x100100004010ULL, 0x1021100108ULL, 0x100100001ULL, 0x10080440ULL,
    0x411001000200ULL, 0x210100040100ULL, 0x41020102ULL, 0x420408ULL, 0x400200ULL, 0x4100200ULL, 0x8010100ULL, 0x1102ULL,
    0x11100ULL, 0x204ULL, 0x101ULL, 0x40ULL, 0x20ULL, 0x20ULL, 0x10ULL, 0x10ULL
};

const uint64_t rook_magics[64] = {
    0xa8002c000108020ULL, 0x6c00049b0002001ULL, 0x100200010090040ULL, 0x2480041000800801ULL, 0x280028004000800ULL, 0x900410008040001ULL, 0x8000100004000ULL, 0x4410110010202ULL,
    0xa0001402000111ULL, 0x4110010005002ULL, 0x40813100201004ULL, 0x6001010022010ULL, 0x11001100100ULL, 0x101100210010ULL, 0x101001010ULL, 0x10108080102ULL,
    0xc0020001001ULL, 0x400c01110102ULL, 0x1100100041000ULL, 0x20044009410100ULL, 0x800100001000202ULL, 0x100080100100ULL, 0x1010202ULL, 0x102004020005ULL,
    0x20011010001ULL, 0x144001000802ULL, 0x400810102ULL, 0x111010110010ULL, 0x1001004081ULL, 0x110401002ULL, 0x10201010ULL, 0x1080102ULL,
    0x40040100402ULL, 0x100802000401ULL, 0x102040004ULL, 0x100101ULL, 0x10010ULL, 0x100200ULL, 0x8010ULL, 0x100040ULL,
    0x4002ULL, 0x41004ULL, 0x100ULL, 0x400ULL, 0x201ULL, 0x200ULL, 0x100ULL, 0x100ULL,
    0x1002ULL, 0x40ULL, 0x2ULL, 0x1001ULL, 0x101ULL, 0x10ULL, 0x1ULL, 0x1ULL,
    0x4005ULL, 0x10ULL, 0x20ULL, 0x2ULL, 0x1ULL, 0x1ULL, 0x1ULL, 0x1ULL
};

const int bishop_bits[64] = { 6, 5, 5, 5, 5, 5, 5, 6, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 7, 7, 7, 7, 5, 5, 5, 5, 7, 9, 9, 7, 5, 5, 5, 5, 7, 9, 9, 7, 5, 5, 5, 5, 7, 7, 7, 7, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6, 5, 5, 5, 5, 5, 5, 6 };
const int rook_bits[64] = { 12, 11, 11, 11, 11, 11, 11, 12, 11, 10, 10, 10, 10, 10, 10, 11, 11, 10, 10, 10, 10, 10, 10, 11, 11, 10, 10, 10, 10, 10, 10, 11, 11, 10, 10, 10, 10, 10, 10, 11, 11, 10, 10, 10, 10, 10, 10, 11, 11, 10, 10, 10, 10, 10, 10, 11, 12, 11, 11, 11, 11, 11, 11, 12 };

bitboard bishop_atk_ref(int sq, bitboard block) {
    bitboard atk = 0;
    int r, f, tr = sq/8, tf = sq%8;
    for (r=tr+1, f=tf+1; r<=7 && f<=7; r++, f++) { atk |= (1ULL << (r*8+f)); if (block & (1ULL << (r*8+f))) break; }
    for (r=tr-1, f=tf+1; r>=0 && f<=7; r--, f++) { atk |= (1ULL << (r*8+f)); if (block & (1ULL << (r*8+f))) break; }
    for (r=tr+1, f=tf-1; r<=7 && f>=0; r++, f--) { atk |= (1ULL << (r*8+f)); if (block & (1ULL << (r*8+f))) break; }
    for (r=tr-1, f=tf-1; r>=0 && f>=0; r--, f--) { atk |= (1ULL << (r*8+f)); if (block & (1ULL << (r*8+f))) break; }
    return atk;
}

bitboard rook_atk_ref(int sq, bitboard block) {
    bitboard atk = 0;
    int r, f, tr = sq/8, tf = sq%8;
    for (r=tr+1; r<=7; r++) { atk |= (1ULL << (r*8+tf)); if (block & (1ULL << (r*8+tf))) break; }
    for (r=tr-1; r>=0; r--) { atk |= (1ULL << (r*8+tf)); if (block & (1ULL << (r*8+tf))) break; }
    for (f=tf+1; f<=7; f++) { atk |= (1ULL << (tr*8+f)); if (block & (1ULL << (tr*8+f))) break; }
    for (f=tf-1; f>=0; f--) { atk |= (1ULL << (tr*8+f)); if (block & (1ULL << (tr*8+f))) break; }
    return atk;
}

bitboard set_occ(int idx, int bits, bitboard mask) {
    bitboard occ = 0;
    for (int i=0; i<bits; i++) {
        int sq = lsb_bit(mask);
        pop_bit(mask, sq);
        if (idx & (1 << i)) set_bit(occ, sq);
    }
    return occ;
}

void init_sliders() {
    for (int sq=0; sq<64; sq++) {
        bitboard b_mask = bishop_atk_ref(sq, 0);
        bitboard r_mask = rook_atk_ref(sq, 0);
        int tr = sq/8, tf = sq%8;
        if (tr > 0) b_mask &= ~(0xFFULL); if (tr < 7) b_mask &= ~(0xFFULL << 56);
        if (tf > 0) b_mask &= ~(0x0101010101010101ULL); if (tf < 7) b_mask &= ~(0x8080808080808080ULL);
        if (tr > 0) r_mask &= ~(0xFFULL); if (tr < 7) r_mask &= ~(0xFFULL << 56);
        if (tf > 0) r_mask &= ~(0x0101010101010101ULL); if (tf < 7) r_mask &= ~(0x8080808080808080ULL);
        bishop_mask[sq] = b_mask; rook_mask[sq] = r_mask;
        for (int i=0; i<(1 << bishop_bits[sq]); i++) {
            bitboard occ = set_occ(i, bishop_bits[sq], b_mask);
            bishop_table[sq][(occ * bishop_magics[sq]) >> (64 - bishop_bits[sq])] = bishop_atk_ref(sq, occ);
        }
        for (int i=0; i<(1 << rook_bits[sq]); i++) {
            bitboard occ = set_occ(i, rook_bits[sq], r_mask);
            rook_table[sq][(occ * rook_magics[sq]) >> (64 - rook_bits[sq])] = rook_atk_ref(sq, occ);
        }
    }
}

void init_leapers() {
    for (int sq=0; sq<64; sq++) {
        bitboard b = (1ULL << sq);
        pawn_atk[WHITE][sq] = (((b << 7) & ~0x8080808080808080ULL) | ((b << 9) & ~0x0101010101010101ULL));
        pawn_atk[BLACK][sq] = (((b >> 7) & ~0x0101010101010101ULL) | ((b >> 9) & ~0x8080808080808080ULL));
        knight_atk[sq] = (((b << 17) & ~0x0101010101010101ULL) | ((b << 15) & ~0x8080808080808080ULL) |
                          ((b << 10) & ~0x0303030303030303ULL) | ((b << 6) & ~0xC0C0C0C0C0C0C0C0ULL) |
                          ((b >> 17) & ~0x8080808080808080ULL) | ((b >> 15) & ~0x0101010101010101ULL) |
                          ((b >> 10) & ~0xC0C0C0C0C0C0C0C0ULL) | ((b >> 6) & ~0x0303030303030303ULL));
        king_atk[sq] = (((b << 8) | (b >> 8) | ((b << 1) & ~0x0101010101010101ULL) | ((b >> 1) & ~0x8080808080808080ULL) |
                         ((b << 7) & ~0x8080808080808080ULL) | ((b << 9) & ~0x0101010101010101ULL) |
                         ((b >> 7) & ~0x0101010101010101ULL) | ((b >> 9) & ~0x8080808080808080ULL)));
    }
}

bitboard get_bishop_atk(int sq, bitboard occ) {
    occ &= bishop_mask[sq]; occ *= bishop_magics[sq]; occ >>= 64 - bishop_bits[sq];
    return bishop_table[sq][occ];
}
bitboard get_rook_atk(int sq, bitboard occ) {
    occ &= rook_mask[sq]; occ *= rook_magics[sq]; occ >>= 64 - rook_bits[sq];
    return rook_table[sq][occ];
}

/* --- 4. ZOBRIST HASHING --- */
uint64_t piece_keys[12][64], side_key, castling_keys[16], ep_keys[64];
uint64_t rand_state = 1070372;
uint64_t rand_64() { rand_state ^= rand_state << 13; rand_state ^= rand_state >> 7; rand_state ^= rand_state << 17; return rand_state; }
void init_zobrist() {
    for (int i=0; i<12; i++) for (int j=0; j<64; j++) piece_keys[i][j] = rand_64();
    side_key = rand_64(); for (int i=0; i<16; i++) castling_keys[i] = rand_64();
    for (int i=0; i<64; i++) ep_keys[i] = rand_64();
}
uint64_t generate_hash(board *b) {
    uint64_t h = 0;
    for (int p=0; p<12; p++) { bitboard bb = b->bb[p]; while (bb) { h ^= piece_keys[p][lsb_bit(bb)]; bb &= (bb - 1); } }
    if (b->side == BLACK) h ^= side_key; h ^= castling_keys[b->castling];
    if (b->ep != NO_SQ) h ^= ep_keys[b->ep]; return h;
}

/* --- 6. MOVE GENERATION --- */
int is_sq_atk(board *b, int sq, int side) {
    if (side == WHITE && (pawn_atk[BLACK][sq] & b->bb[PAWN])) return 1;
    if (side == BLACK && (pawn_atk[WHITE][sq] & b->bb[PAWN+6])) return 1;
    if (knight_atk[sq] & (side == WHITE ? b->bb[KNIGHT] : b->bb[KNIGHT+6])) return 1;
    if (king_atk[sq] & (side == WHITE ? b->bb[KING] : b->bb[KING+6])) return 1;
    bitboard occ = b->occ[BOTH];
    if (get_bishop_atk(sq, occ) & (side == WHITE ? (b->bb[BISHOP]|b->bb[QUEEN]) : (b->bb[BISHOP+6]|b->bb[QUEEN+6]))) return 1;
    if (get_rook_atk(sq, occ) & (side == WHITE ? (b->bb[ROOK]|b->bb[QUEEN]) : (b->bb[ROOK+6]|b->bb[QUEEN+6]))) return 1;
    return 0;
}

void generate_moves(board *b, move_list *list) {
    int s = b->side; bitboard occ = b->occ[BOTH], us = b->occ[s], them = b->occ[s^1];
    for (int p=0; p<6; p++) {
        bitboard bb = b->bb[p + s*6];
        while (bb) {
            int f = lsb_bit(bb);
            if (p == PAWN) {
                int t = (s == WHITE) ? f + 8 : f - 8;
                if (t >= 0 && t <= 63 && !get_bit(occ, t)) {
                    if ((s == WHITE && f >= A7) || (s == BLACK && f <= H2)) { for (int pr=KNIGHT; pr<=QUEEN; pr++) add_move(list, encode_move(f, t, PAWN, 7, pr, 0, 0, 0)); }
                    else { add_move(list, encode_move(f, t, PAWN, 7, 7, 0, 0, 0));
                        int t2 = (s == WHITE) ? f + 16 : f - 16;
                        if (((s == WHITE && f >= A2 && f <= H2) || (s == BLACK && f >= A7 && f <= H7)) && !get_bit(occ, t2)) add_move(list, encode_move(f, t2, PAWN, 7, 7, 1, 0, 0));
                    }
                }
                bitboard atk = pawn_atk[s][f] & them;
                while (atk) {
                    int t = lsb_bit(atk); int cap = 7; for (int cp=0; cp<6; cp++) if (get_bit(b->bb[cp+(s^1)*6], t)) cap = cp;
                    if ((s == WHITE && f >= A7) || (s == BLACK && f <= H2)) { for (int pr=KNIGHT; pr<=QUEEN; pr++) add_move(list, encode_move(f, t, PAWN, cap, pr, 0, 0, 0)); }
                    else add_move(list, encode_move(f, t, PAWN, cap, 7, 0, 0, 0));
                    pop_bit(atk, t);
                }
                if (b->ep != NO_SQ && (pawn_atk[s][f] & (1ULL << b->ep))) add_move(list, encode_move(f, b->ep, PAWN, PAWN, 7, 0, 1, 0));
            } else {
                bitboard atk; if (p == KNIGHT) atk = knight_atk[f] & ~us; else if (p == BISHOP) atk = get_bishop_atk(f, occ) & ~us; else if (p == ROOK) atk = get_rook_atk(f, occ) & ~us; else if (p == QUEEN) atk = (get_bishop_atk(f, occ) | get_rook_atk(f, occ)) & ~us; else atk = king_atk[f] & ~us;
                while (atk) { int t = lsb_bit(atk); int cap = 7; for (int cp=0; cp<6; cp++) if (get_bit(b->bb[cp+(s^1)*6], t)) cap = cp; add_move(list, encode_move(f, t, p, cap, 7, 0, 0, 0)); pop_bit(atk, t); }
            }
            if (p == KING) {
                if (s == WHITE) {
                    if ((b->castling & WK) && !get_bit(occ, F1) && !get_bit(occ, G1) && !is_sq_atk(b, E1, BLACK) && !is_sq_atk(b, F1, BLACK)) add_move(list, encode_move(E1, G1, KING, 7, 7, 0, 0, 1));
                    if ((b->castling & WQ) && !get_bit(occ, D1) && !get_bit(occ, C1) && !get_bit(occ, B1) && !is_sq_atk(b, E1, BLACK) && !is_sq_atk(b, D1, BLACK)) add_move(list, encode_move(E1, C1, KING, 7, 7, 0, 0, 1));
                } else {
                    if ((b->castling & BK) && !get_bit(occ, F8) && !get_bit(occ, G8) && !is_sq_atk(b, E8, WHITE) && !is_sq_atk(b, F8, WHITE)) add_move(list, encode_move(E8, G8, KING, 7, 7, 0, 0, 1));
                    if ((b->castling & BQ) && !get_bit(occ, D8) && !get_bit(occ, C8) && !get_bit(occ, B8) && !is_sq_atk(b, E8, WHITE) && !is_sq_atk(b, D8, WHITE)) add_move(list, encode_move(E8, C8, KING, 7, 7, 0, 0, 1));
                }
            }
            bb &= (bb - 1);
        }
    }
}

/* --- 7. MAKE / UNMAKE --- */
void make_move(board *b, move m) {
    b->history[b->h_ply++] = (undo){ b->hash, b->ep, b->castling, b->clock };
    int f = m_from(m), t = m_to(m), p = m_piece(m), cap = m_cap(m), side = b->side;
    pop_bit(b->bb[p+side*6], f); b->hash ^= piece_keys[p+side*6][f];
    if (m_prom(m) != 7) { set_bit(b->bb[m_prom(m)+side*6], t); b->hash ^= piece_keys[m_prom(m)+side*6][t]; }
    else { set_bit(b->bb[p+side*6], t); b->hash ^= piece_keys[p+side*6][t]; }
    if (cap != 7) {
        int cap_sq = t; if (m_ep(m)) cap_sq = (side == WHITE) ? t-8 : t+8;
        pop_bit(b->bb[cap+(side^1)*6], cap_sq); b->hash ^= piece_keys[cap+(side^1)*6][cap_sq]; b->clock = 0;
    } else b->clock = (p == PAWN) ? 0 : b->clock + 1;
    if (m_dbl(m)) { b->ep = (side == WHITE) ? f+8 : f-8; b->hash ^= ep_keys[b->ep]; }
    else { if (b->ep != NO_SQ) b->hash ^= ep_keys[b->ep]; b->ep = NO_SQ; }
    if (m_cast(m)) {
        if (t == G1) { pop_bit(b->bb[ROOK], H1); set_bit(b->bb[ROOK], F1); b->hash ^= piece_keys[ROOK][H1] ^ piece_keys[ROOK][F1]; }
        else if (t == C1) { pop_bit(b->bb[ROOK], A1); set_bit(b->bb[ROOK], D1); b->hash ^= piece_keys[ROOK][A1] ^ piece_keys[ROOK][D1]; }
        else if (t == G8) { pop_bit(b->bb[ROOK+6], H8); set_bit(b->bb[ROOK+6], F8); b->hash ^= piece_keys[ROOK+6][H8] ^ piece_keys[ROOK+6][F8]; }
        else if (t == C8) { pop_bit(b->bb[ROOK+6], A8); set_bit(b->bb[ROOK+6], D8); b->hash ^= piece_keys[ROOK+6][A8] ^ piece_keys[ROOK+6][D8]; }
    }
    b->hash ^= castling_keys[b->castling];
    if (p == KING) b->castling &= (side == WHITE) ? ~(WK|WQ) : ~(BK|BQ);
    if (f == A1 || t == A1) b->castling &= ~WQ; if (f == H1 || t == H1) b->castling &= ~WK;
    if (f == A8 || t == A8) b->castling &= ~BQ; if (f == H8 || t == H8) b->castling &= ~BK;
    b->hash ^= castling_keys[b->castling] ^ side_key;
    b->side ^= 1; b->ply++;
    for (int i=0; i<3; i++) b->occ[i] = 0; for (int i=0; i<6; i++) { b->occ[WHITE] |= b->bb[i]; b->occ[BLACK] |= b->bb[i+6]; } b->occ[BOTH] = b->occ[WHITE] | b->occ[BLACK];
}

void unmake_move(board *b, move m) {
    b->h_ply--; b->side ^= 1; b->ply--;
    b->hash = b->history[b->h_ply].hash; b->ep = b->history[b->h_ply].ep; b->castling = b->history[b->h_ply].castling; b->clock = b->history[b->h_ply].clock;
    int f = m_from(m), t = m_to(m), p = m_piece(m), cap = m_cap(m), s = b->side;
    if (m_prom(m) != 7) pop_bit(b->bb[m_prom(m)+s*6], t); else pop_bit(b->bb[p+s*6], t);
    set_bit(b->bb[p+s*6], f);
    if (cap != 7) { int cap_sq = t; if (m_ep(m)) cap_sq = (s == WHITE) ? t-8 : t+8; set_bit(b->bb[cap+(s^1)*6], cap_sq); }
    if (m_cast(m)) {
        if (t == G1) { set_bit(b->bb[ROOK], H1); pop_bit(b->bb[ROOK], F1); }
        else if (t == C1) { set_bit(b->bb[ROOK], A1); pop_bit(b->bb[ROOK], D1); }
        else if (t == G8) { set_bit(b->bb[ROOK+6], H8); pop_bit(b->bb[ROOK+6], F8); }
        else if (t == C8) { set_bit(b->bb[ROOK+6], A8); pop_bit(b->bb[ROOK+6], D8); }
    }
    for (int i=0; i<3; i++) b->occ[i] = 0; for (int i=0; i<6; i++) { b->occ[WHITE] |= b->bb[i]; b->occ[BLACK] |= b->bb[i+6]; } b->occ[BOTH] = b->occ[WHITE] | b->occ[BLACK];
}

/* --- 8. EVALUATION --- */
const int piece_val[6][2] = {{82,94}, {337,281}, {365,297}, {477,512}, {1025,936}, {0,0}};
const int pst[6][64] = {
    {0,0,0,0,0,0,0,0, 5,10,10,-20,-20,10,10,5, 5,-5,-10,0,0,-10,-5,5, 0,0,0,20,20,0,0,0, 5,5,10,25,25,10,5,5, 10,10,20,30,30,20,10,10, 50,50,50,50,50,50,50,50, 0,0,0,0,0,0,0,0},
    {-50,-40,-30,-30,-30,-30,-40,-50, -40,-20,0,5,5,0,-20,-40, -30,5,10,15,15,10,5,-30, -30,0,15,20,20,15,0,-30, -30,5,15,20,20,15,5,-30, -30,0,10,15,15,10,0,-30, -40,-20,0,0,0,0,-20,-40, -50,-40,-30,-30,-30,-30,-40,-50},
    {-20,-10,-10,-10,-10,-10,-10,-20, -10,0,0,0,0,0,0,-10, -10,0,5,10,10,5,0,-10, -10,5,5,10,10,5,5,-10, -10,0,10,10,10,10,0,-10, -10,10,10,10,10,10,10,-10, -10,5,0,0,0,0,5,-10, -20,-10,-10,-10,-10,-10,-10,-20},
    {0,0,0,0,0,0,0,0, 5,10,10,10,10,10,10,5, -5,0,0,0,0,0,0,-5, -5,0,0,0,0,0,0,-5, -5,0,0,0,0,0,0,-5, -5,0,0,0,0,0,0,-5, -5,0,0,0,0,0,0,-5, 0,0,0,5,5,0,0,0},
    {-20,-10,-10,-5,-5,-10,-10,-20, -10,0,0,0,0,0,0,-10, -10,0,5,5,5,5,0,-10, -5,0,5,5,5,5,0,-5, 0,0,5,5,5,5,0,-5, -10,5,5,5,5,5,0,-10, -10,0,5,0,0,0,0,-10, -20,-10,-10,-5,-5,-10,-10,-20},
    {-30,-40,-40,-50,-50,-40,-40,-30, -30,-40,-40,-50,-50,-40,-40,-30, -30,-40,-40,-50,-50,-40,-40,-30, -30,-40,-40,-50,-50,-40,-40,-30, -20,-30,-30,-40,-40,-30,-30,-20, -10,-20,-20,-20,-20,-20,-20,-10, 20,20,0,0,0,0,20,20, 20,30,10,0,0,10,30,20}
};

int evaluate(board *b) {
    int mg = 0, eg = 0, ph = 0;
    for (int p=0; p<6; p++) {
        bitboard w = b->bb[p], bl = b->bb[p+6];
        while (w) { int sq = lsb_bit(w); mg += piece_val[p][0] + pst[p][sq]; eg += piece_val[p][1] + pst[p][sq]; ph += (p==1||p==2?1 : p==3?2 : p==4?4 : 0); pop_bit(w, sq); }
        while (bl) { int sq = lsb_bit(bl); mg -= piece_val[p][0] + pst[p][sq^56]; eg -= piece_val[p][1] + pst[p][sq^56]; ph += (p==1||p==2?1 : p==3?2 : p==4?4 : 0); pop_bit(bl, sq); }
    }
    int mg_w = (ph > 24) ? 24 : ph; int eg_w = 24 - mg_w; int score = (mg * mg_w + eg * eg_w) / 24; return (b->side == WHITE) ? score : -score;
}

/* --- 9. SEARCH --- */
typedef struct { uint64_t h; move m; int s, d, f; } tt_entry;
tt_entry *tt; int tt_size; int history[12][64]; move killer[2][256];
void init_tt(int mb) { tt_size = (mb*1024*1024)/sizeof(tt_entry); tt = calloc(tt_size, sizeof(tt_entry)); }
int score_move(board *b, move m, move hash_m) {
    if (m == hash_m) return 1000000;
    if (m_cap(m) != 7) return 100000 + (piece_val[m_cap(m)][0]*10) - piece_val[m_piece(m)][0];
    if (m == killer[0][b->ply]) return 9000; if (m == killer[1][b->ply]) return 8000;
    return history[m_piece(m)+b->side*6][m_to(m)];
}
int quiescence(board *b, int a, int beta) {
    int stand = evaluate(b); if (stand >= beta) return beta; if (stand > a) a = stand;
    move_list l = {0}; generate_moves(b, &l);
    for (int i=0; i<l.count; i++) {
        if (m_cap(l.moves[i]) == 7) continue; make_move(b, l.moves[i]);
        int king_sq = lsb_bit(b->bb[KING + (b->side^1)*6]); if (is_sq_atk(b, king_sq, b->side)) { unmake_move(b, l.moves[i]); continue; }
        int s = -quiescence(b, -beta, -a); unmake_move(b, l.moves[i]); if (s >= beta) return beta; if (s > a) a = s;
    }
    return a;
}
int pvs(board *b, int d, int a, int beta) {
    uint64_t h = b->hash; tt_entry *e = &tt[h % tt_size]; int original_alpha = a;
    if (e->h == h && e->d >= d) { if (e->f == 0) return e->s; if (e->f == 1 && e->s >= beta) return beta; if (e->f == 2 && e->s <= a) return a; }
    if (d <= 0) return quiescence(b, a, beta);
    move_list l = {0}; generate_moves(b, &l); int scores[256]; for (int i=0; i<l.count; i++) scores[i] = score_move(b, l.moves[i], e->m);
    int searched = 0, best_s = -30000; move best_m = 0;
    for (int i=0; i<l.count; i++) {
        for (int j=i+1; j<l.count; j++) if (scores[j] > scores[i]) { int t=scores[i]; scores[i]=scores[j]; scores[j]=t; move m=l.moves[i]; l.moves[i]=l.moves[j]; l.moves[j]=m; }
        make_move(b, l.moves[i]); int king_sq = lsb_bit(b->bb[KING + (b->side^1)*6]);
        if (is_sq_atk(b, king_sq, b->side)) { unmake_move(b, l.moves[i]); continue; }
        int s; if (searched == 0) s = -pvs(b, d-1, -beta, -a); else { s = -pvs(b, d-1, -a-1, -a); if (s > a && s < beta) s = -pvs(b, d-1, -beta, -a); }
        unmake_move(b, l.moves[i]); searched++;
        if (s > best_s) { best_s = s; best_m = l.moves[i]; if (s > a) { a = s; if (s >= beta) {
            if (m_cap(l.moves[i]) == 7) { killer[1][b->ply] = killer[0][b->ply]; killer[0][b->ply] = l.moves[i]; history[m_piece(l.moves[i])+b->side*6][m_to(l.moves[i])] += d*d; }
            e->h = h; e->m = best_m; e->s = s; e->d = d; e->f = 1; return beta;
        }}}
    }
    if (searched == 0) return is_sq_atk(b, lsb_bit(b->bb[KING+b->side*6]), b->side^1) ? -29000 + b->ply : 0;
    e->h = h; e->m = best_m; e->s = a; e->d = d; e->f = (a >= beta) ? 1 : (a > original_alpha ? 0 : 2); return a;
}

/* --- 10. UCI --- */
void print_move(move m) { printf("%c%c%c%c%s", m_from(m)%8+'a', m_from(m)/8+'1', m_to(m)%8+'a', m_to(m)/8+'1', m_prom(m)==KNIGHT?"n":m_prom(m)==BISHOP?"b":m_prom(m)==ROOK?"r":m_prom(m)==QUEEN?"q":""); }
move parse_move(board *b, char *s) {
    move_list l = {0}; generate_moves(b, &l);
    int f = (s[0]-'a')+(s[1]-'1')*8, t = (s[2]-'a')+(s[3]-'1')*8, pr = 7;
    if (strlen(s) > 4) { if (s[4]=='n') pr=KNIGHT; else if (s[4]=='b') pr=BISHOP; else if (s[4]=='r') pr=ROOK; else if (s[4]=='q') pr=QUEEN; }
    for (int i=0; i<l.count; i++) if (m_from(l.moves[i])==f && m_to(l.moves[i])==t && m_prom(l.moves[i])==pr) return l.moves[i]; return 0;
}
void uci_loop() {
    board b = {0}; init_tt(64); char line[4096]; setbuf(stdout, NULL);
    while (fgets(line, sizeof(line), stdin)) {
        if (!strncmp(line, "uci", 3)) printf("id name BitBlitz 1.0\nid author YourName\nuciok\n");
        else if (!strncmp(line, "isready", 7)) printf("readyok\n");
        else if (!strncmp(line, "ucinewgame", 10)) memset(tt, 0, tt_size*sizeof(tt_entry));
        else if (!strncmp(line, "position", 8)) {
            for (int i=0; i<12; i++) b.bb[i] = 0; b.bb[ROOK]=0x81; b.bb[KNIGHT]=0x42; b.bb[BISHOP]=0x24; b.bb[QUEEN]=0x08; b.bb[KING]=0x10; b.bb[PAWN]=0xFF00;
            b.bb[ROOK+6]=0x8100000000000000ULL; b.bb[KNIGHT+6]=0x4200000000000000ULL; b.bb[BISHOP+6]=0x2400000000000000ULL; b.bb[QUEEN+6]=0x0800000000000000ULL; b.bb[KING+6]=0x1000000000000000ULL; b.bb[PAWN+6]=0x00FF000000000000ULL;
            for (int i=0; i<3; i++) b.occ[i] = 0; for (int i=0; i<6; i++) { b.occ[WHITE]|=b.bb[i]; b.occ[BLACK]|=b.bb[i+6]; } b.occ[BOTH]=b.occ[WHITE]|b.occ[BLACK];
            b.side=WHITE; b.castling=15; b.ep=NO_SQ; b.hash=generate_hash(&b);
            char *mv = strstr(line, "moves"); if (mv) { mv += 6; char *t = strtok(mv, " \n"); while (t) { move m = parse_move(&b, t); if (m) make_move(&b, m); t = strtok(NULL, " \n"); } }
        } else if (!strncmp(line, "go", 2)) { pvs(&b, 8, -30000, 30000); tt_entry *e = &tt[b.hash % tt_size]; printf("bestmove "); print_move(e->m); printf("\n"); }
        else if (!strncmp(line, "quit", 4)) break;
    }
}
int main() { init_zobrist(); init_sliders(); init_leapers(); uci_loop(); return 0; }
