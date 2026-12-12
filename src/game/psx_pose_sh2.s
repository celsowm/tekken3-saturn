/* The SH-2 routines of psx_pose.c: the rotation product and the parts loop of compose. The C in
 * psx_pose.c is the definition (the host builds and tests it); on the SH-2 it checks the
 * arguments and calls these, and T3_SH2_KERNEL_VERIFY runs both and counts any difference.
 *
 * Rotation product: r[i][j] = sat16(floor(sum_k a[i][k]*b[k][j] / 4096)), the GTE's MVMVA with
 * sf=1 lm=0. MAC.W with S clear keeps the exact 64-bit sum. b's column j is read in place at a
 * stride of 6 bytes (one add #4 after each post-incremented mac.w), so b is not transposed.
 *   A sum s fits when MACH is the sign of MACL and s + 2^27 < 2^28; then s<<4 holds floor(s/4096)
 *   in its high half, which swap.w moves down and mov.w stores. Otherwise the result is 0x7FFF,
 *   or 0x8000 when MACH is negative (the saturation is out of line).
 *
 * place: origin_k = parent.origin_k + floor(sum_j parent.rot[k][j]*offset_j / 4096), each held
 * to +-T3_PSX_UNIT_LIMIT or the whole compose fails. MAC.L needs 32-bit operands, so the
 * parent's rows are widened once into 36 bytes of stack; the offset is read in the part table. */

/* Internal: r3 a   r4 b   r5 out   r6 0x08000000   r7 0xF0000000.
 * Leaves r3 = a+18 and r4 = b; uses r0 r1 r2 and MAC. Returns with rts. */
	.macro DOT off,ra,rb
	clrmac
	mac.w @r3+,@r4+
	add #4,r4
	mac.w @r3+,@r4+
	add #4,r4
	mac.w @r3+,@r4+
	.if \ra
	add #\ra,r3
	.endif
	add #\rb,r4
	sts mach,r1
	sts macl,r0
	mov r0,r2
	shll r2
	subc r2,r2
	cmp/eq r1,r2
	bf .Lsat\off
	mov r0,r2
	add r6,r2
	tst r7,r2
	bf .Lsat\off
	shll2 r0
	shll2 r0
	swap.w r0,r0
.Lput\off:
	mov.w r0,@(\off,r5)
	.endm

	.macro SAT off
.Lsat\off:
	shll r1
	movt r0
	mov #-1,r2
	shlr16 r2
	shlr r2
	bra .Lput\off
	add r2,r0
	.endm

/* One row of place: k is the row, r1 walks the widened rows, r2 the offset, r3 parent.origin,
 * r6 the limit and r7 twice the limit, r12 the result joint. */
	.macro PLACE k
	clrmac
	mac.l @r1+,@r2+
	mac.l @r1+,@r2+
	mac.l @r1+,@r2+
	add #-12,r2
	mov.l @(4*\k,r3),r5
	sts mach,r0
	sts macl,r4
	shll16 r0
	shll2 r0
	shll2 r0
	shlr8 r4
	shlr2 r4
	shlr2 r4
	or r4,r0
	add r5,r0
	mov r0,r4
	add r6,r4
	cmp/hi r7,r4
	bt .Lfail
	mov.l r0,@(20+4*\k,r12)
	.endm

/* int32_t t3_psx_compose_parts_sh2(const t3_psx_part_t parts[22], const t3_psx_matrix_t slots[18],
 *     uint32_t valid_slots, const t3_psx_joint_t* root, t3_psx_joint_t result[22])
 * The caller has checked the arguments and the table's topology (parents before children,
 * slots below 22, offsets within the limit). Writes only the parts it composes (rotation, the
 * zero pad, origin) and returns their mask, or -1 when a coordinate leaves the limit.
 * Registers through the loop:
 *   r8 the part   r9 slots   r10 valid_slots   r11 root   r12 the part's result joint
 *   r13 the mask so far   r14 the part's bit
 * Stack: @(0..32) the parent's widened rows   @(36) result */
	.section .text.t3_psx_compose_parts_sh2,"ax",@progbits
	.align 2
	.global _t3_psx_compose_parts_sh2
	.type _t3_psx_compose_parts_sh2,@function
_t3_psx_compose_parts_sh2:
	mov.l r8,@-r15
	mov.l r9,@-r15
	mov.l r10,@-r15
	mov.l r11,@-r15
	mov.l r12,@-r15
	mov.l r13,@-r15
	mov.l r14,@-r15
	sts.l pr,@-r15
	mov.l @(32,r15),r12
	add #-40,r15
	mov.l r12,@(36,r15)
	mov r4,r8
	mov r5,r9
	mov r6,r10
	mov r7,r11
	mov #0,r13
	mov #1,r14
.Lpart:
	/* Slots 18 to 21 (attachments) and slots without a rotation leave the part out. */
	mov.b @(1,r8),r0
	mov #18,r1
	cmp/hs r1,r0
	bt .Lnext
	shll2 r0
	mov.l .Lbits,r1
	mov.l @(r0,r1),r2
	tst r2,r10
	bt .Lnext
	mov r0,r4
	shll2 r4
	shlr r0
	add r0,r4
	add r9,r4
	/* The parent: the root, or an earlier part that was composed. */
	mov.b @r8,r0
	cmp/pz r0
	bf/s .Lparent
	mov r11,r3
	shll2 r0
	mov.l @(r0,r1),r2
	tst r2,r13
	bt .Lnext
	shll2 r0
	shll r0
	mov.l @(36,r15),r3
	add r0,r3
.Lparent:
	mov.l .LK,r6
	mov.l .LM,r7
	bsr .Lmul
	mov r12,r5
	mov #0,r0
	mov.w r0,@(18,r12)
	add #-18,r3
	mov.w @r3+,r0
	mov.l r0,@(0,r15)
	mov.w @r3+,r0
	mov.l r0,@(4,r15)
	mov.w @r3+,r0
	mov.l r0,@(8,r15)
	mov.w @r3+,r0
	mov.l r0,@(12,r15)
	mov.w @r3+,r0
	mov.l r0,@(16,r15)
	mov.w @r3+,r0
	mov.l r0,@(20,r15)
	mov.w @r3+,r0
	mov.l r0,@(24,r15)
	mov.w @r3+,r0
	mov.l r0,@(28,r15)
	mov.w @r3+,r0
	mov.l r0,@(32,r15)
	add #2,r3
	mov.l .Llimit,r6
	mov.l .Llimit2,r7
	mov r15,r1
	mov r8,r2
	add #4,r2
	PLACE 0
	PLACE 1
	PLACE 2
	or r14,r13
.Lnext:
	add #16,r8
	add #32,r12
	mov.l .Llast,r0
	cmp/eq r0,r14
	bf/s .Lpart
	shll r14
	mov r13,r0
.Lreturn:
	add #40,r15
	lds.l @r15+,pr
	mov.l @r15+,r14
	mov.l @r15+,r13
	mov.l @r15+,r12
	mov.l @r15+,r11
	mov.l @r15+,r10
	mov.l @r15+,r9
	rts
	mov.l @r15+,r8
.Lfail:
	bra .Lreturn
	mov #-1,r0

	/* bf reaches 256 bytes: the first five saturate before the entry, the rest after rts. */
	SAT 0
	SAT 2
	SAT 4
	SAT 6
	SAT 8
/* void t3_psx_mul_rot_sh2(const t3_psx_matrix_t* a, const t3_psx_matrix_t* b,
 *     t3_psx_matrix_t* out)   out must not be a or b (the C wrapper takes care of that). */
	.global _t3_psx_mul_rot_sh2
	.type _t3_psx_mul_rot_sh2,@function
_t3_psx_mul_rot_sh2:
	mov r4,r3
	mov r5,r4
	mov r6,r5
	mov.l .LK,r6
	mov.l .LM,r7
.Lmul:
	DOT 0,-6,-12
	DOT 2,-6,-12
	DOT 4,0,-18
	DOT 6,-6,-12
	DOT 8,-6,-12
	DOT 10,0,-18
	DOT 12,-6,-12
	DOT 14,-6,-12
	DOT 16,0,-18
	rts
	nop
	SAT 10
	SAT 12
	SAT 14
	SAT 16
	.align 2
.Lbits:
	.long _t3_psx_bits
.LK:
	.long 0x08000000
.LM:
	.long 0xF0000000
.Llimit:
	.long 1000000
.Llimit2:
	.long 2000000
.Llast:
	.long 0x00200000
	.size _t3_psx_compose_parts_sh2,.-_t3_psx_compose_parts_sh2

/* FK: ten Euler matrices, t3_psx_euler_matrix of psx_pose.c in the same GTE order. The caller
 * has checked that every entry of the trig table is within +-4096 (unit_trig in psx_pose.c), so
 * no product saturates: |a*b| <= 2^24 and each floor(a*b/4096) is again within +-4096. Then
 * gpf(a,b) is muls.w and bits 12..27 of the product (shll2 twice, swap.w), and only the low 16
 * bits of every value matter: muls.w reads them, and the wrapped sums are stored as halfwords.
 * The table is little-endian at an even address: mov.w and swap.b. */
	.macro GPF a,b,t
	muls.w \a,\b
	sts macl,\t
	shll2 \t
	shll2 \t
	swap.w \t,\t
	.endm
/* One angle: r0 = ((angle & 0xFFFF) >> 4) << 1 = (angle >> 3) & 0x1FFE; sine at data, cosine
 * at data + 0x800. */
	.macro ANGLE s,c
	mov.w @r8+,r0
	extu.w r0,r0
	shlr2 r0
	shlr2 r0
	add r0,r0
	mov.w @(r0,r9),\s
	mov.w @(r0,r13),\c
	swap.b \s,\s
	swap.b \c,\c
	.endm

/* void t3_psx_pose_fk_sh2(const int16_t pose[49], const uint8_t* trig_data,
 *     t3_psx_matrix_t out[18])   Writes slots 0 1 11 2 3 7 6 10 14 17 from channels 19..48.
 * r8 the channel   r9 trig   r13 trig+0x800   r10 out   r11 the slot offsets   r12 the count
 * r14 the matrix   r1 sx  r2 cx  r3 sy  r4 cy  r5 sz  r6 cz */
	.section .text.t3_psx_pose_fk_sh2,"ax",@progbits
	.align 2
	.global _t3_psx_pose_fk_sh2
	.type _t3_psx_pose_fk_sh2,@function
_t3_psx_pose_fk_sh2:
	mov.l r8,@-r15
	mov.l r9,@-r15
	mov.l r10,@-r15
	mov.l r11,@-r15
	mov.l r12,@-r15
	mov.l r13,@-r15
	mov.l r14,@-r15
	mov r4,r8
	add #38,r8
	mov r5,r9
	mov #8,r13
	shll8 r13
	add r5,r13
	mov r6,r10
	mov.l .Lfk_slots,r11
	mov #10,r12
.Lfk_matrix:
	mov.w @r11+,r14
	ANGLE r1,r2
	ANGLE r3,r4
	ANGLE r5,r6
	add r10,r14
	GPF r4,r2,r0
	mov.w r0,@(16,r14)	/* m22 = c3 = gpf(cy,cx) */
	GPF r4,r6,r0
	mov.w r0,@(0,r14)	/* m00 = c1 = gpf(cy,cz) */
	GPF r4,r5,r0
	mov.w r0,@(6,r14)	/* m10 = c2 = gpf(cy,sz) */
	GPF r1,r4,r0
	mov.w r0,@(14,r14)	/* m21 = a3 = gpf(sx,cy) */
	neg r3,r0
	mov.w r0,@(12,r14)	/* m20 = -sy */
	GPF r1,r6,r4		/* a1 = gpf(sx,cz) */
	GPF r2,r5,r7		/* cxsz = gpf(cx,sz) */
	GPF r7,r3,r0
	sub r4,r0
	mov.w r0,@(10,r14)	/* m12 = floor(cxsz*sy/4096) - a1 */
	GPF r3,r4,r0
	sub r7,r0
	mov.w r0,@(2,r14)	/* m01 = gpf(sy,a1) - cxsz */
	GPF r1,r5,r4		/* a2 = gpf(sx,sz) */
	GPF r2,r6,r7		/* cxcz = gpf(cx,cz) */
	GPF r3,r4,r0
	add r7,r0
	mov.w r0,@(8,r14)	/* m11 = cxcz + gpf(sy,a2) */
	GPF r3,r7,r0
	add r4,r0
	dt r12
	bf/s .Lfk_matrix
	mov.w r0,@(4,r14)	/* m02 = a2 + gpf(sy,cxcz) */
	mov.l @r15+,r14
	mov.l @r15+,r13
	mov.l @r15+,r12
	mov.l @r15+,r11
	mov.l @r15+,r10
	mov.l @r15+,r9
	rts
	mov.l @r15+,r8
	.align 2
.Lfk_slots:
	.long .Lfk_offsets
.Lfk_offsets:	/* slot * 18 for slots 0 1 11 2 3 7 6 10 14 17 */
	.short 0,18,198,36,54,126,108,180,252,306
	.size _t3_psx_pose_fk_sh2,.-_t3_psx_pose_fk_sh2
