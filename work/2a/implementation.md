# Project 2A Implementation Plan

> Working doc for converting `assembler.c` from P1A → P2A.
> Add notes / questions / status markers (TODO / DONE / SKIP) freely.

---

## 1. What changes conceptually from P1A to P2A?

**P1A:** assembly → final machine code (`.mc`). One file, fully resolved.

**P2A:** assembly → **object file** (`.obj`). Same instruction encoding as P1A, **plus** extra sections so the linker can later combine multiple files. The object file has 5 parts in order:

| Section          | Size               | Contents                                                                  |
| ---------------- | ------------------ | ------------------------------------------------------------------------- |
| Header           | 1 line             | `<text_size> <data_size> <symbol_size> <reloc_size>` separated by spaces  |
| Text             | `t` = # instr      | Machine code for each non-`.fill` instruction (lines 0..M-1)              |
| Data             | `d` = # `.fill`s   | Machine code for each `.fill` (lines M..M+N-1)                            |
| Symbol table     | `s`                | Global labels: defined here OR referenced but undefined                   |
| Relocation table | `r`                | Every label use **except `beq`** (so linker can fix addresses)            |

**Key invariant the spec adds:** instructions come first, then `.fill`s — no mixing. We already enforce this via `checkForInstructionsAfterFill`.

---

## 2. Local vs. global labels (the big new concept)

Distinguishing local from global is by **the first character** of the label:

- **Local**: starts with lowercase `a–z`. Scope = this file only. **Must be defined at assembly time** (else error).
- **Global**: starts with uppercase `A–Z`. Scope = all linked files. **May be undefined at assembly time** — temporarily resolved to `0`, fixed by the linker.

Special case: `Stack` is a global label that **must be treated as undefined** by the assembler (even if defined locally — linker will reject definitions). For us this just means: resolve it as 0 + add it to the symbol table as `U`.

---

## 3. Label resolution rules (what value goes in the machine code)

When an `lw` / `sw` / `.fill` uses a label as its argument:

| Label case                                       | Value to encode             | Symbol table entry | Relocation entry |
| ------------------------------------------------ | --------------------------- | ------------------ | ---------------- |
| Local label, defined locally                     | label's address (P1 style)  | none               | yes              |
| Local label, **not defined**                     | **error: exit(1)**          | —                  | —                |
| Global label, defined locally                    | label's address (P1 style)  | `<lbl> T/D <off>`  | yes              |
| Global label, undefined (incl. `Stack`)          | `0`                         | `<lbl> U 0`        | yes              |

For `beq`:

- Label **must be defined locally** (any local label OR a globally-defined-locally label). Undefined → error.
- PC-relative offset is computed exactly as in P1A.
- **No relocation entry** (beq can't cross files; linker doesn't need to touch it).

The "address" of a label in P1 style = its line number in the file, where instructions occupy lines `0..M-1` and `.fill`s occupy lines `M..M+N-1`. This is what we already compute.

---

## 4. Symbol table — format and rules

One line per entry: `<label> <T|D|U> <offset>`

- `T` → defined in **Text** section. `offset` = line index within Text.
- `D` → defined in **Data** section. `offset` = line index within Data (i.e. `absolute_addr - text_size`).
- `U` → undefined (referenced but not defined here). `offset` = `0`.

Rules:

- Only **global** labels go in the symbol table. Local labels never appear.
- Each symbol appears **at most once**, even if used multiple times.
- Order doesn't matter.
- A global label defined here AND referenced here = single `T`/`D` entry (not `U`).

---

## 5. Relocation table — format and rules

One line per entry: `<offset> <opcode> <label>`

- `offset` = line index within the **section the use is in**:
  - For an `lw`/`sw` using a label → offset within Text
  - For a `.fill <label>` → offset within Data
- `opcode` = the literal opcode string (`lw`, `sw`, `.fill`)
- Includes uses of **both local and global** labels (linker may need to shift local labels too if files are concatenated)
- **Excludes `beq`**
- Order doesn't matter

So `r` = (count of `lw`/`sw` with a label arg) + (count of `.fill <label>`).

---

## 6. Error checking changes

P1A errors still required (per spec §3.3):
- Undefined **local** symbolic addresses (was: any undefined → exit 1)
- `beq` to undefined symbolic address
- Duplicate label definitions
- `offsetField` doesn't fit in 16 bits
- Unrecognized opcodes
- Register operands not int or not in `[0,7]`

**Loosened**: undefined **global** labels are NOT an error — they get resolved to 0 and recorded in the symbol table.

`exit(1)` on error, `exit(0)` on success.

---

## 7. Concrete code changes in `assembler.c`

### 7.0 Already done ✅

- [x] Removed `endsWith` and extension-check warnings/errors (no longer apply — output is `.obj`).
- [x] Added `checkForInstructionsAfterFill` (enforces "instructions first, then `.fill`s").
- [x] Extended `struct lbs_st` with `bool is_global` (set at label-definition time via `isupper(label[0])`).
- [x] Added `text_size` and `data_size` counters to the first pass (incremented based on whether the opcode is `.fill`).

### 7.1 First pass — label tracking (DONE)

`struct lbs_st` now carries `{ lb, ln_num, is_global }`. After the first pass we have:
- `text_size` = count of non-`.fill` lines
- `data_size` = count of `.fill` lines
- `lbs[]` table with each label's address AND whether it's global

**Globality lookup for later phases:**
- A **defined** label → look it up in `lbs[]` and read `is_global` directly. No need to re-check the first character.
- An **undefined** label (referenced but not in `lbs[]`) → fall back to checking `isupper(label[0])` on the use-site name. Only globals can legitimately be undefined; an undefined lowercase label means the user wrote a bad reference and we must error.

### 7.2 Helper not needed

Since `is_global` is stored on every defined label and used inline at the few use-sites where we look at an undefined name, we don't need a standalone `isGlobal()` helper. The `isupper(label[0])` fallback is short enough to inline.

### 7.3 Output handling — concrete design

#### Why we can't stream

The spec mandates the order **Header → Text → Data → Symbol → Relocation**, and the header contains all four section sizes on one line. Two of those sizes (`s` = symbol count, `r` = relocation count) are only known *after* we've scanned every line and seen every label use. So we cannot emit the header until the whole input has been processed.

Spec hints (§3.2):
- Header is fixed at 1 line: `<text_size> <data_size> <symbol_count> <reloc_count>` space-separated.
- Symbol & relocation table entries "can appear in any order" — so we don't need to preserve any particular order; insertion order is fine.
- Text/Data use the same hex formatting as P1A → reuse `printHexToFile`.

#### Approaches considered

| Approach                                     | Verdict                                                                                        |
| -------------------------------------------- | ---------------------------------------------------------------------------------------------- |
| Stream as we go, then `fseek` to fix header  | ❌ Header is variable-width; seeking back to overwrite is fragile.                              |
| Write Text/Data/Symbol/Reloc to **temp files**, concat at end | ❌ Extra file-I/O complexity, no benefit at our scale.                |
| **Buffer everything in memory, then emit**   | ✅ Simple, MAXLINELENGTH is 1000 so memory is trivial, matches starter code style.              |

→ **Decision: in-memory buffering.**

The starter code's commented-out `print_inst_machine_code(inFilePtr, outFilePtr)` (spec §3.6) is an alternative for students who didn't finish P1A: it emits only the Text section using the instructor's solution, leaving you to append Data/Symbol/Reloc yourself. Since we have a working P1A, we ignore it and do all four sections ourselves.

#### Data structures (add near `struct lbs_st`)

```c
struct sym_st {
    char lb[MAXLINELENGTH];
    char loc;          // 'T', 'D', or 'U'
    int offset;        // line offset within T or D; 0 for U
};

struct reloc_st {
    int offset;        // text_ct at time of lw/sw use, or data_ct at time of .fill use
    char op[8];        // "lw", "sw", or ".fill"
    char lb[MAXLINELENGTH];
};
```

#### Buffers (add in `main` after the first pass)

```c
int text_mc[MAXLINELENGTH];
int data_mc[MAXLINELENGTH];
int text_ct = 0, data_ct = 0;

struct sym_st syms[MAXLINELENGTH];
int sym_ct = 0;

// Worst case ~ text_size + data_size, so MAXLINELENGTH is enough
struct reloc_st relocs[MAXLINELENGTH];
int reloc_ct = 0;
```

#### Phase ordering (replaces the existing second-pass loop)

**1. Pre-populate symbol table from `lbs[]`** — sweep once before the second pass:

```c
for (int i = 0; i < lb_ct; i++) {
    if (lbs[i].is_global) {
        strcpy(syms[sym_ct].lb, lbs[i].lb);
        if (lbs[i].ln_num < text_size) {
            syms[sym_ct].loc = 'T';
            syms[sym_ct].offset = lbs[i].ln_num;
        } else {
            syms[sym_ct].loc = 'D';
            syms[sym_ct].offset = lbs[i].ln_num - text_size;
        }
        sym_ct++;
    }
}
```

This handles "locally-defined global labels" (T/D entries). Local labels are skipped — they never appear in the symbol table.

**2. Second pass — buffer text/data/relocs, add U symbols on demand.**

- For each opcode case (add, nor, lw, sw, beq, jalr, halt, noop):
  - Compute `mc` as today.
  - Replace the trailing `printHexToFile(outFilePtr, mc)` with `text_mc[text_ct++] = mc;`.
- For `.fill`:
  - Compute the value as today.
  - Replace the trailing `printHexToFile` with `data_mc[data_ct++] = value;`.
- For each label use in `lw` / `sw` / `.fill` (NOT `beq`), also:
  - Add a relocation entry (see step 3).
  - If the label is an undefined global, ensure a U symbol entry exists (see step 4).
- Drop `mc_ln_ct` — `text_ct` now serves the same role (PC-relative offset for `beq`).

**3. Relocation entry helper** (inline or factor out):

```c
relocs[reloc_ct].offset = is_lw_or_sw ? text_ct : data_ct;
strcpy(relocs[reloc_ct].op, opcode);
strcpy(relocs[reloc_ct].lb, used_label);
reloc_ct++;
```

Note: read the offset **before** you've bumped `text_ct` / `data_ct` for the current line, so it reflects this line's index, not the next one's.

**4. U-symbol dedup helper:**

```c
static void add_u_symbol(struct sym_st *syms, int *sym_ct, const char *lb) {
    for (int i = 0; i < *sym_ct; i++) {
        if (strcmp(syms[i].lb, lb) == 0) return;  // already present (T/D or U)
    }
    strcpy(syms[*sym_ct].lb, lb);
    syms[*sym_ct].loc = 'U';
    syms[*sym_ct].offset = 0;
    (*sym_ct)++;
}
```

Called when we see a label use that is **not** found in `lbs[]` AND starts with uppercase (or is the special `Stack`).

If the label is uppercase but **is** in `lbs[]`, it's already been entered as T/D in phase 1 — don't add U.

**5. Emit at the very end of `main`:**

```c
fprintf(outFilePtr, "%d %d %d %d\n", text_size, data_size, sym_ct, reloc_ct);
for (int i = 0; i < text_ct; i++) printHexToFile(outFilePtr, text_mc[i]);
for (int i = 0; i < data_ct; i++) printHexToFile(outFilePtr, data_mc[i]);
for (int i = 0; i < sym_ct; i++)
    fprintf(outFilePtr, "%s %c %d\n", syms[i].lb, syms[i].loc, syms[i].offset);
for (int i = 0; i < reloc_ct; i++)
    fprintf(outFilePtr, "%d %s %s\n", relocs[i].offset, relocs[i].op, relocs[i].lb);
```

Sanity: `text_ct == text_size` and `data_ct == data_size` by the end (we counted these the same way in pass 1).

#### Special case: `Stack`

`Stack` is a global label (uppercase). Spec §3.1.2 says treat it as undefined for assembly purposes. Two ways to enforce:
- **(a)** During label-use lookup, if the label name is exactly `"Stack"`, skip the `lbs[]` lookup and force the "undefined global" path → resolves to 0 and adds a U entry.
- **(b)** Trust the linker to error on a defined `Stack` and rely on the input being well-formed.

Recommended: **(a)** — one extra `strcmp` is cheap and safer. Easy way: at the start of any label-arg branch, set a flag if `strcmp(arg, "Stack") == 0` and use it to bypass the `lbs[]` lookup.

#### TODO checklist for §7.3

- [x] Add `struct sym_st` and `struct reloc_st` near `struct lbs_st`.
- [x] In `main` after first pass: allocate buffers (`text_mc`, `data_mc`, `syms`, `relocs` + counters).
- [x] In second-pass loop: replace `printHexToFile(outFilePtr, mc)` with append to `text_mc[]` / `data_mc[]` based on opcode.
- [x] Drop `mc_ln_ct`; use `text_ct` for `beq` PC-relative math.
- [x] Run the phase-1 sweep of `lbs[]` to fill T/D symbol entries (between first pass and second pass).
- [x] At end of `main`, emit Header + Text + Data + Symbol + Relocation in that order.
- [x] For `beq`: undefined → error regardless of local/global (no reloc). _(Already correct — clarified the error message + added a comment.)_
- [x] In second-pass loop, U-symbol handling for `lw` / `sw` / `.fill`:
  - [x] If undefined uppercase label: resolve value to 0, dedup-add U entry inline (no helper, per "primitive" preference).
  - [x] If undefined lowercase label: existing error path still fires (`offsetField == -99999` / `filled == 0` after the new uppercase check).
  - [x] Style: use bare `isupper(arg[0])` (no `(unsigned char)` cast) to match the rest of the file. The cast is the portable-C best practice for non-ASCII input, but LC2K labels are ASCII-only (enforced earlier by `isalnum`), so it can't actually fire here.
- [x] Relocation entries for label uses in `lw` / `sw` / `.fill` (offset = `text_ct` or `data_ct`, captured pre-bump).
- [x] `Stack` special case — wrapped `lbs[]` lookup in `if (strcmp(arg, "Stack") != 0)`. Uses always resolve to 0 + add U entry. Definitions of `Stack` still appear as T/D in symbol table (linker's job to error on those, per §4.5).
- [x] (Skipped: `add_u_symbol` helper — kept the dedup loop inlined per user decision; small duplication accepted.)

---

### 7.4 Next-step options (pick one)

Now that the structs, buffers, and the basic text/data buffering are in place, the remaining work splits into several roughly-independent chunks. Here are four sensible next moves, ordered roughly from "smallest / easiest to verify" to "most central to the project":

#### Option A — Final emit block first (smallest, fastest dopamine hit)

Drop a print block at the end of `main`:

```c
fprintf(outFilePtr, "%d %d %d %d\n", text_size, data_size, sym_ct, reloc_ct);
for (int i = 0; i < text_ct; i++) printHexToFile(outFilePtr, text_mc[i]);
for (int i = 0; i < data_ct; i++) printHexToFile(outFilePtr, data_mc[i]);
// (sym/reloc loops here — will print nothing until they're populated)
```

- **Why first:** lets you run the assembler on any P1A-style input and immediately verify the **header line + text + data** are correct. Symbol/reloc tables stay empty for now (so the header will show `... 0 0`) but the structural shape of the output is correct from this point on.
- **Risk:** none — purely additive. You'll see "almost right" output and can iterate.
- **Verification:** run on a `.as` file with no global labels at all (e.g. modify the P1A sample). Header should read `<t> <d> 0 0`, followed by `t` text words then `d` data words.

#### Option B — T/D symbol sweep (the easy mechanical phase 1)

Add the loop that sweeps `lbs[]` and fills in T/D entries for every locally-defined global, right after the rewind and before the second pass starts:

```c
for (int i = 0; i < lb_ct; i++) {
    if (lbs[i].is_global) {
        strcpy(syms[sym_ct].lb, lbs[i].lb);
        if (lbs[i].ln_num < text_size) {
            syms[sym_ct].loc = 'T';
            syms[sym_ct].offset = lbs[i].ln_num;
        } else {
            syms[sym_ct].loc = 'D';
            syms[sym_ct].offset = lbs[i].ln_num - text_size;
        }
        sym_ct++;
    }
}
```

- **Why next:** isolated, no error paths, uses only data we already have from pass 1.
- **Pairs well with Option A:** once both are done, a test file with a defined global label (e.g. `Foo .fill 5`) will produce a header with `s = 1` and a symbol-table line `Foo D 0`.

#### Option C — Tighten `beq` (smallest semantic change)

In the `beq` branch, after the `lbs[]` lookup:

- If `offsetField == -99999` (label not found) → `error: beq to undefined label ... exit(1)` regardless of whether the label is local or global.
- No reloc entry, no symbol entry generated by this use.

- **Why bother now:** beq is the only opcode where undefined-global is *still* an error (because beq can't cross files). Getting this right early means you can safely focus on lw/sw/.fill where the rules are different.
- **Independent of A and B.**

#### Option D — Full label-use overhaul (the big chunk, do last)

Tackle `lw`, `sw`, `.fill` label arguments together since the logic is nearly identical:

1. Add the `add_u_symbol` helper.
2. For each of lw / sw / .fill, after the `lbs[]` lookup:
   - If label found locally → use its address (P1 behavior).
   - If label not found AND uppercase (or `Stack`) → set offsetField/fill_val to `0`, call `add_u_symbol`.
   - If label not found AND lowercase → error + exit(1).
3. **Always** add a relocation entry for label uses (whether the label was found or not).
4. Use `text_ct` as the reloc offset for lw/sw, `data_ct` for .fill — capture *before* the buffer-append at the bottom of the loop bumps the counter.

- **Why last:** this is the heart of P2A and depends on the helpers from B (so syms[] exists with T/D entries and dedup works correctly).

##### Where to put the code (concrete map)

Both the **U symbol entries** (the other half of the symbol table) and **every reloc entry** are generated from *use sites*, never from definitions. So they live in the same place: inside each `else { ... }` branch in `lw` / `sw` / `.fill` — the branch that fires when the arg isn't a number (i.e., it's a label).

That existing pattern:

```c
} else {
    for (int i = 0; i < lb_ct; ++i) {
        if (strcmp(lbs[i].lb, arg2) == 0) {
            offsetField = lbs[i].ln_num;
            break;
        }
    }
}
if (offsetField == -99999) {
    printf("error: label undefined %s\n", arg2);
    exit(1);
}
```

Gets replaced (sketch — adapt arg2/arg0 and text_ct/data_ct per opcode):

```c
} else {
    // 1. Stack always treated as undefined-global; skip lbs[] lookup
    bool resolved = false;
    if (strcmp(arg2, "Stack") != 0) {
        for (int i = 0; i < lb_ct; ++i) {
            if (strcmp(lbs[i].lb, arg2) == 0) {
                offsetField = lbs[i].ln_num;
                resolved = true;
                break;
            }
        }
    }
    if (!resolved) {
        if (isupper((unsigned char)arg2[0]) || strcmp(arg2, "Stack") == 0) {
            offsetField = 0;                       // undefined global → 0
            add_u_symbol(syms, &sym_ct, arg2);     // dedup'd U row
        } else {
            printf("error: undefined local label %s\n", arg2);
            exit(1);
        }
    }

    // 2. Always emit a reloc row (local OR global, defined OR not)
    relocs[reloc_ct].offset = text_ct;             // use data_ct in the .fill branch
    strcpy(relocs[reloc_ct].op, "lw");             // "sw" or ".fill" elsewhere
    strcpy(relocs[reloc_ct].lb, arg2);
    reloc_ct++;
}
```

…and **delete** the `if (offsetField == -99999) { ... }` block that immediately follows, since every code path now resolves explicitly.

##### Why local labels still get reloc entries

Even though local labels don't enter the symbol table, they *do* get a reloc entry. Reason: when the linker concatenates files, a local label in file_1.as moves to a different absolute address (it now sits *after* file_0's text). The reloc table tells the linker "this instruction encodes a local-label address — please re-resolve it." So:

- Symbol table U entry → only for **globals** the linker must resolve from another file.
- Reloc table entry → for **every** label use (local or global), since either kind of label can shift.

##### Quick reference

| Table row     | Generated when                                          | Where in code                                                              |
| ------------- | ------------------------------------------------------- | -------------------------------------------------------------------------- |
| Symbol `T/D`  | A locally-defined global label                          | Pre-pass-2 sweep of `lbs[]` (done in §B)                                   |
| Symbol `U`    | A use references a global not in `lbs[]` (incl. Stack)  | The `else` branch of `lw`/`sw`/`.fill`, via `add_u_symbol` (deduped)       |
| Relocation    | Any label use in `lw`/`sw`/`.fill` (local or global)    | Same `else` branch, unconditionally                                        |

---

### Recommended order

**A → B → C → D.** Reasons:
- A gives you a runnable end-to-end pipeline immediately, even with empty tables.
- B is mechanical and fills in half the symbol table without touching any control flow.
- C is a small focused error-path change that's easy to test.
- D is the largest change and benefits from having A/B/C done so you can verify each new label case against real output.

After D you can also wire in the small `Stack` special case (one `strcmp` per label-arg branch). Mark items off in the §7.3 checklist as you go.

_(Old §7.4–§7.6 merged into §7.3 and the Option blocks above.)_

---

## 8. Header sanity check vs. the worked example

Spec example `count5_0.obj` header: `6 1 1 2`

- 6 instructions in Text ✓ (lw, lw, jalr, beq, beq, halt)
- 1 `.fill` (`five .fill 5`) ✓
- 1 symbol entry (`SubAdr U 0`) — SubAdr is used by `lw` but not defined here ✓
- 2 relocation entries (`0 lw five`, `1 lw SubAdr`) — beq is excluded ✓

Note `done` and `start` don't appear anywhere (local labels) ✓

---

## 9. Progress tracker

- [x] §7.0 Remove `endsWith`, add `checkForInstructionsAfterFill`
- [x] §7.1 First-pass: compute `text_size`, `data_size`; store `is_global` on each label
- [x] §7.2 (skipped — no helper needed, use `lbs[i].is_global` or `isupper(label[0])` inline)
- [ ] §7.3 Output buffering & emit
  - [x] Structs `sym_st`, `reloc_st` defined
  - [x] Buffers `text_mc`, `data_mc`, `syms`, `relocs` declared
  - [x] Second-pass loop buffers into `text_mc`/`data_mc` (no more streaming)
  - [x] `mc_ln_ct` removed; `text_ct` used for beq PC math
  - [x] **Option A:** final emit block (header + text + data + sym + reloc loops)
  - [x] **Option B:** T/D symbol sweep from `lbs[]`
  - [x] **Option C:** beq tightened (undefined → error always — already correct in P1A code; clarified message)
  - [x] **Option D part 1:** lw / sw / .fill now allow undefined uppercase labels → resolve to 0 + add inline U-symbol entry (dedup'd)
  - [x] **Option D part 2:** Relocation table entries for every label use in lw / sw / .fill (offset = text_ct or data_ct captured pre-bump; one row per label use including locals)
  - [x] **Option D part 3:** `Stack` special case — `lbs[]` lookup wrapped in `if (strcmp(arg, "Stack") != 0) { ... }`. Uses resolve to 0 + U entry. Local definitions of Stack remain in T/D for linker to detect.
- [x] Verify Text / Data / Symbol sections against `count5_0.as` and `count5_1.as` (match spec; reloc rows still missing)
- [x] Test suite written in `project_2/tests/2a/` — 12 good + 2 error tests
- [x] Added 4 more tests (complex, defined_global_used, negative_offset, multi_symbols) targeting categories likely to expose bugs A/B/C/E/F/I/K
- [ ] Resubmit to autograder and see new bug-exposure count (currently 7/12 pre-addition; targeting 10/12)
- [ ] Write test cases (need ≥4 buggy instructor assemblers exposed)

### Smoke-test status — assembler logic complete

Both spec examples now match the expected `.obj` **byte-for-byte**:

- `count5_0.as` → `count5_0.obj`: header `6 1 1 2`, six text words, one data word, `SubAdr U 0`, `0 lw five`, `1 lw SubAdr` ✓
- `count5_1.as` → `count5_1.obj`: header `3 2 1 2`, three text words, two data words, `SubAdr D 1`, `0 lw neg1`, `1 .fill subOne` ✓

Stack test (`Stack` referenced by lw, sw, and .fill, never defined): single `Stack U 0` symbol row (deduped across three uses), three reloc rows (`0 lw Stack`, `1 sw Stack`, `0 .fill Stack`), uses all resolve to 0 ✓

Assembler logic is feature-complete for P2A.

### Test suite

Located at `project_2/tests/2a/` (matching the P1 pattern of `project_1/tests/1a/`):

| File | Exercises |
| --- | --- |
| `spec.as` | The worked example from spec §9 (the gold reference) |
| `global_T.as` | Global label defined in text → `T` symbol entry |
| `global_D.as` | Global label defined in data → `D` symbol entry |
| `undef_global.as` | Undefined global → `U` entry, value resolved to 0, two relocs |
| `stack.as` | `Stack` label across lw/sw/.fill → single `U` entry (deduped), 3 relocs |
| `fill_label.as` | `.fill <label>` for both local and global labels (data-section relocs) |
| `local_only.as` | All-local labels: empty symbol table but reloc entry still emitted |
| `data_only.as` | File with no instructions (text_size = 0) |
| `dedup.as` | Same undefined global used 3 times → single U row, 3 reloc rows |
| `complex.as` | Mixed bag: all opcodes (add/nor/lw/sw/beq/jalr/halt/noop), T+D+U symbols, beq to globally-defined-locally label (no reloc), .fill with both local and global labels |
| `defined_global_used.as` | Global defined locally AND referenced 3× → single `D` row + 3 reloc rows |
| `negative_offset.as` | lw/sw with negative numeric offset (`-1`, `-32768`) and max positive (`32767`) — stresses 16-bit sign extension |
| `multi_symbols.as` | 4 locally-defined globals (2 T, 2 D) + 2 undefined globals = 6-row symbol table; stresses ordering and section classification |
| `error_undef_local.as` | Undefined local label → `exit(1)` |
| `error_beq_undef.as` | `beq` to undefined global → `exit(1)` (not a relaxed rule) |
| ~~`error_inst_after_fill.as`~~ | **Removed** — caused a false positive on the autograder (see note below) |

All 12 good tests assemble; the 2 error tests exit non-zero in our assembler.

#### Note on `error_inst_after_fill.as`

Removed after autograder rejected it as a "false positive." The reference solution exits with code **2** on instruction-after-`.fill` (it's literally the same `checkForInstructionsAfterFill` from the starter code). The autograder treats reference-exit-code-2 tests as not mutation-testable because every reasonable assembler will behave identically on them.

`error_undef_local.as` and `error_beq_undef.as` survive because the instructor's reference solution per spec §3.6 *doesn't* check for undefined labels — it silently resolves them to 0. So:
- The reference produces a valid `.obj` (exit 0)
- Our assembler errors (exit 1)
- Buggy variants behave in yet other ways
- → mutation testing still distinguishes correct from buggy ✓

Only the one error check the reference itself enforces (instructions-after-.fill) is unusable as a student test.

#### Autograder score & next steps

Previously: **7/12 buggy instructor solutions exposed → 2.8/4 points** for mutation testing. Bugs A, B, C, E, F, I, K not yet hit. Score formula is linear up to 10: `score = min(bugs, 10) / 10 * 4`.

Added 4 new tests targeting plausible buggy-variant divergences:
- `complex.as` — all opcodes + mixed symbol types (catches encoding bugs, beq-in-reloc bugs, section-classification bugs)
- `defined_global_used.as` — defined-and-used global (catches "global got U instead of T/D" bugs)
- `negative_offset.as` — edge offsets (catches sign-extension / masking bugs)
- `multi_symbols.as` — 6-symbol table (catches dedup, ordering, section bugs)

Resubmit to see new score.
- [ ] Write test cases (see spec §3.7, need ≥4 buggy assemblers exposed for submission)

---

## 10. Open questions / notes

_(add anything we're unsure about here — easier to revisit than to lose)_

- Q: Does `Stack` get a symbol-table entry only if referenced, or always? → spec says "treated as an undefined global label", so it follows the normal rule: only if used.
- Q: If a global label is referenced AND defined here, do we still emit a relocation entry? → Yes. Linker still may shift addresses across files.
- Q: `jalr` never takes a label arg in LC2K, so it's not in the relocation table. (Confirmed by example.)
