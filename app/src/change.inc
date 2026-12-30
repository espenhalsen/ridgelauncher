/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Changing words in the memory of another program (decisions D-069 and D-072; docs/tests/T-0012).
 *
 * Included by copy.c and nothing else. It stands on copy.c's rules for looking at another
 * program: which programs are never opened, that every page is asked about before it is
 * touched, and the proof that a handle reads what it should. What is added here is the one
 * thing the program had no way to do before: to write. It exists in the unit's program only.
 *
 * What is changed lies in memory and nowhere else. A restart of the unit, or of the program
 * that was changed, puts everything back as it was.
 *
 * THE RULES. Each is kept by the code below, not by whoever writes the plan.
 *
 * 1. THE STICK'S WORD. Nothing is written unless the stick holds RIDGE\write.txt. A plan with
 *    a line that changes something, on a stick without that file, changes nothing.
 *
 * 2. ONLY WHAT A LINE NAMES. The program has no change of its own built in. A line names the
 *    program, what is expected to stand there now, and what is to stand there instead:
 *
 *      change NAME find N1,N2,... places MIN-MAX put M1,M2,...
 *          a run of numbers (words of 32 bits) to look for in what the program holds of its own
 *          and may write; it has to be found at no fewer than MIN and no more than MAX places,
 *          and at each of them the numbers that differ between the two lists are written
 *      change NAME find ... places MIN-MAX put ... object LIBRARY DISTANCE
 *          the same, and the line says what the numbers are part of: an object of a class of
 *          that library, whose table of functions has its address DISTANCE bytes (hexadecimal)
 *          ahead of the first number; or, with a minus sign, an object of that library that
 *          follows the numbers in the same thing, DISTANCE bytes behind the first of them. A
 *          line may say two such things, and each place has to bear out one of them (rule 4,
 *          the last way)
 *      change NAME find ... places MIN-MAX put ... class LIBRARY OFFSET DISTANCE
 *          the same, and the numbers count only where they are part of an object of one class
 *          of that library: the class whose table of functions lies OFFSET bytes (hexadecimal)
 *          into the library as the named program has it loaded. The address of that table has
 *          to stand DISTANCE bytes (hexadecimal) ahead of the first number. Where the numbers
 *          stand in anything else they are no place of the line and are left alone (rule 3,
 *          its last paragraph; from version 0.7.1). Only in a line with "find", never together
 *          with "object", and nothing may follow it
 *      change NAME at ADDRESS expect W1,W2,... put V1,V2,...
 *          the same for words at a named address (hexadecimal)
 *      restore
 *          put back every word this program has changed and still knows of
 *
 *    Half a line is never acted on.
 *
 * 3. ONLY WHERE WHAT IS EXPECTED IS FOUND. A run that is found at more or fewer places than
 *    the line allows, at places that lie over each other, or whose search could not be made
 *    whole (every question about the program's addresses answered, every page that was to be
 *    read read), is not touched at all. Every word of every place is looked at before anything
 *    is written. Then, place by place, every word of the place is looked at once more and the
 *    words that differ are written one after the other, each read again right before its write.
 *    Between that last look and the write there is nothing but the calls themselves: no file is
 *    touched and no line is written to the log. If a line cannot be carried out whole, what it
 *    has written so far is put back. A word that holds a third number after it was written has
 *    been written by the program itself in the meantime: that is said, and the word is the
 *    program's own again, left alone and off the record.
 *
 *    A line with "class" is for a program that keeps far more than a search reads. The home
 *    screen program has some 240 MB of its own in use, 200 MB of it in two stretches that are
 *    in use from end to end (its maps, T-0011 to T-0016), and what it draws is made of small
 *    objects of the interface library's classes. Such a line looks for its numbers only in
 *    runs of at most one megabyte, where a run is the pages of one stretch that follow on each
 *    other, are in use and can be written by the program. A longer run is not read, and the
 *    log says how much was passed over: the line's count of places is the count of what it
 *    looked through, and numbers that stand in a run that was passed over are not seen and
 *    not changed. The library has to be among those the system lists for the program, where
 *    libraries lie, and larger than OFFSET, or nothing is read at all. A place counts only if
 *    the word DISTANCE bytes ahead of its first number, in a page in use of the same stretch
 *    that the program can write, holds exactly the address of the class's table of functions;
 *    where that could not be asked or read, the search was not whole and nothing is written.
 *    The word is read again, through the handle that writes, before anything of the line goes
 *    on record, and once more together with the last look at the numbers of its place, right
 *    before the writes of that place. In a stretch that shows nothing, the same word is the
 *    proof of rule 4's last way, and it has to hold that one address, not just any address
 *    inside the library.
 *
 * 4. ONLY THE NAMED PROGRAM'S OWN WORKING MEMORY. A page in use that the program itself can
 *    write, below where libraries lie, in a stretch of memory that the system shows to be the
 *    program's alone. On the unit every page in use is answered for alike, whatever it is
 *    (verified in its maps, T-0007 to T-0013); what tells is the pages of the same stretch that
 *    are only set aside: those of a view of a file, which other programs may share, and those
 *    of a program file say so. So the whole stretch a word was set aside with is asked about:
 *    it must hold at least one page that is only set aside, and every such page must be of the
 *    kind a program's own memory has. A stretch in which every page is in use cannot be told
 *    from a view of a file and is not written into, unless it showed itself before: when a
 *    word in it was changed, which is on record (rule 7), or when the program was looked
 *    through earlier in this same life of this program by a line "know NAME". Such a line
 *    asks about everything the named program has, reads nothing, writes nothing, and
 *    remembers each stretch that shows itself to be the program's own just then, by where it
 *    was set aside and how far it reaches. A stretch that is in use to its last page when a
 *    word in it is to be changed is taken for what it showed if it is still set aside at the
 *    same address and still reaches exactly as far (in the car a phone session takes the
 *    stretch that holds the renderer's numbers into use: its maps before and during the
 *    session of T-0014). What is remembered is never written down: another start of this
 *    program knows nothing, and writes nothing there.
 *    The last way is for a stretch that was in use to its last page already when the program
 *    was first looked through, so that it never showed anything (in one of four sessions the
 *    renderer's numbers lay in such a stretch, T-0011; and the system gives a program no list
 *    of another program's heap blocks, read from its own library on 2026-12-28). There the
 *    system shows nothing, and what the memory holds has to tell: a line may say that its
 *    numbers are part of an object of a class of a named library, or are followed by one.
 *    Then the word that many bytes ahead of the numbers (or behind the first of them), in
 *    the same stretch, has to hold an address inside that library as the named program has
 *    it loaded, by the system's list of its libraries; the
 *    stretch has to lie behind the program's own file as it lies in memory, which is known
 *    from a look through the program in this same run ("know NAME": the file reaches as far
 *    as the last stretch that showed itself to be part of a program file; on the unit the
 *    page with a program's header is not in memory, so that its header cannot say); and
 *    every page looked at has to be in use and one the program can write. An object of a library's
 *    class with the address of its table of functions in front lies where a program keeps
 *    what it makes while it runs, and not in a view of a file. This is a weaker kind of
 *    proof than the two before it, which go by what the system says, and it is used only
 *    where they have nothing to go by: never against what a page that is only set aside
 *    says, and never for a stretch that is known and has changed (decision D-082).
 *    Code and constants of a program of the car
 *    (pages the program cannot write itself) are not changed by this version at all, and
 *    libraries never: their pages are shared by every program that has them loaded. Never the
 *    system's own program, never a host of drivers or services, never the watchdog, never this
 *    program or a copy of it (but for the one copy that is started to be changed, rule 6).
 *
 * 5. WHOLE WORDS, READ BACK, WRITTEN DOWN. Every write is one word of four bytes at an address
 *    that is a multiple of four, made in one call; it is read back afterwards; and the log gets
 *    a line with the address, what stood there, and what stands there now. What the word holds
 *    afterwards decides, not what the system said of the write.
 *
 * 6. THE PROOF FIRST. Once in this program's life, before its first change, it starts a copy
 *    of itself that holds four numbers and one instruction for this purpose, changes two of the
 *    numbers by the very steps above, and lets the copy say, by the code it ends with, what it
 *    saw change. A word in a program of the car is changed only if the copy saw its numbers
 *    change; the copy also says that in its own memory as soon as it has seen it, and that word
 *    is read before its instruction is touched, so that what becomes of the copy afterwards
 *    takes nothing away from it. The instruction in the copy is changed as well (its page opened for the one write,
 *    the processor told, the page closed to exactly what it was and looked at afterwards), to
 *    learn whether the unit lets a page of code be changed; nothing of the car's rests on that
 *    in this version. Where the unit does not open the page (it did not in the car, T-0014),
 *    the one write is tried into the page as it stands, in this copy and nowhere else: a
 *    system may take such a write for the sake of its own tools.
 *
 * 7. A WAY BACK WITHOUT A RESTART. Every word a line is to change is put on record, with what
 *    stands there, before the first of them is written: in memory, and in the program's data
 *    folder, where the record is written whole, pushed down to storage and read back. A line
 *    whose words cannot be put on record is not carried out. The record is kept in two files
 *    written in turn (changed.txt and changed.2.txt, os.c), each closed by a line with the
 *    number of words and a checksum, so that the one before the last is still whole if the
 *    last write is cut short. It is read in before this start writes anything; if a record is
 *    there and cannot be read, nothing is changed and nothing is put back. "restore" puts back
 *    each word that still holds what was written, and leaves alone a word that holds anything
 *    else. A word whose program is no longer running went with that program and is taken off
 *    the record. With each word the record keeps where its stretch of memory was set aside, as
 *    the system said when the stretch showed itself to be the program's own (rule 4). A program
 *    takes the set-aside pages of such a stretch into use as it needs them, and after that the
 *    stretch shows nothing: in the car a phone session did that to the stretch with the first
 *    words this program ever changed, and the way back was refused (T-0012). So for the way
 *    back the stretch need not show itself a second time. It has to be the same stretch, by the
 *    address it was set aside at; no page of it may say that it is anything else; the page has
 *    to be in use and one the program can write; and the word has to hold what was written. A
 *    word whose stretch is another one now went with its stretch: it is left alone and taken
 *    off the record. So did a word whose page is no longer in use: a program that gives a page
 *    back loses what stood in it. Where the way back could not look at the programs, open the
 *    one it needs or get a word written, it is made again a moment later, three times in all
 *    (copy.c), with the list of programs and the questions about this program asked anew: one
 *    answer that fails must not leave a word changed that a second look would have put back.
 *    The record is this package's own: a later package does not see it. In the
 *    careful run that follows a run that was cut short, "restore" is left out with everything
 *    else that touches another program; a restart of the unit is the way back then.
 *
 *    From version 0.7.0 a word is known again by more than what it holds. The phone program and
 *    the video chain make things for a phone session and hand them back when it is over; the
 *    memory of such a thing may be given out again, and a word of the new thing that happens to
 *    hold the number this program wrote is not this program's word. So the record keeps, with
 *    each word, the run of numbers the line found it in: where the run begins, how many numbers
 *    it has, which of them the line changes, and a checksum of the ones it leaves as they are.
 *    A word is put back only while those still stand beside it, each in a page that is in use,
 *    the program's own and of the same stretch (the pages are asked about before a number of
 *    the run is read); where they do not, what the word was part of is gone, and the word is
 *    left alone and taken off the record. For this to hold, no two lines may be known by each
 *    other's numbers: a line whose numbers lie over a run that is on record from another line
 *    is not carried out.
 *
 *    A word that was changed behind a line "needs plane N" that held had its sense from the
 *    plane that this program moved (planes.inc). It goes back as soon as a reading finds that
 *    plane no longer standing as this program put it, or no longer on record, without waiting
 *    for "restore"; from then on no later line of that plan changes anything. Only words that
 *    were new to the record behind that line are such words.
 *
 * 8. NOTHING ON STORAGE but that record and the log. No file of the unit is changed. */

#if RIDGE_CE

#define CHANGE_WORDS 16                    /* a run of numbers is at most this long */
#define CHANGE_PLACES 8                    /* and may stand at this many places at most */
#define CHANGE_KEPT 64                     /* words the record holds */
#define CHANGE_KEPT_FOR_THE_PROOF 3        /* of those, the ones no line may take: the copy's words always have room */
#define CHANGE_LINE_MOST (CHANGE_WORDS * CHANGE_PLACES) /* words one line can name; more than the record holds, which is checked */
#define CHANGE_SEARCH_MOST (64u << 20)     /* a search that would read more than this is not made */
#define CLASS_RUN_MOST (1u << 20)          /* a line with "class" passes over a run of pages in use that is longer than this */
#define CHANGE_NAME 40                     /* a program's name on record, with its end */
#define ACCESS_TO_WRITE 0x0438u            /* ask, read, write, and change a page's protection */
#define PAGE_OPEN 0x40u                    /* read, write and run: what a page of code is opened to for one write */
#define KIND_OF_A_PROGRAM_FILE 0x1000000u  /* what the system says of the set-aside pages of a program or library */
#define STRETCH_PARTS 4096u                /* a stretch of memory answered for in more parts than this is not looked through */
#define TARGET_READY_MS 4000u              /* how long the copy that is to be changed gets to say that it is ready */
#define TARGET_SAID_MS 2000u               /* how long it gets to say, in its own memory, that it saw its numbers change */
#define TARGET_END_MS 12000u               /* and how long it is waited for after the changes */
#define TARGET_SEEN_MS 2000u               /* a copy that ends later than this after its instruction was written was not shown
                                              the change by the call that tells the processor: it came to it by itself, later */
#define RECORD_TEXT (CHANGE_KEPT * 140 + 160)
#define RECORD_HEAD "ridge changed words 3 "
#define RECORD_HEAD_2 "ridge changed words 2 "      /* as versions 0.5.1 and 0.6.0 wrote it: without the run a word is part of */
#define RECORD_HEAD_BEFORE "ridge changed words 1 " /* as version 0.5.0 wrote it: without the stretch either */

typedef struct {
    u32 process_id;
    uptr address;
    u32 before; /* what stood there before this program first wrote it: what "restore" puts back */
    u32 after;  /* what this program has written there */
    u32 also;   /* what it is about to write there, while a write is under way; otherwise the same as after */
    uptr stretch; /* where the stretch it lies in was set aside, as the system said when the stretch showed itself to be the
                     program's own; 0 when that is not known (a word of the copy for the proof, or a record of version 0.5.0) */
    uptr run;      /* where the run of numbers begins that the word was found as a part of; 0 when it is part of none on
                      record (a word of the copy for the proof, or a record written before version 0.7.0) */
    u32 run_shape; /* how many numbers the run has (the low byte), and which of them the line changed (bit 8 + k for the k-th) */
    u32 run_sum;   /* the checksum of the numbers of the run that the line left as they were, in their order */
    int with_the_plane; /* in memory only: changed behind a line "needs plane N" that held, and put back when that plane no
                           longer stands where this program put it (planes.inc) */
    wch name[CHANGE_NAME];
} Changed;

static Changed changed[CHANGE_KEPT];
static i32 changed_count;
static int record_state;     /* 0 not looked for yet; 1 read in, or none was there; -1 one is there and cannot be read */
static int record_last = -1; /* which of the two files holds the newest whole record; -1 when there is none yet */
static u32 record_sequence;  /* counts the writes of the record: the file with the higher number is the newer */

static struct {
    int tried;
    int data; /* the copy saw its numbers change */
    int code; /* the copy saw its instruction change */
} proof;

static struct {
    u32 id;
    HANDLE handle;
} writing; /* the one program that is open for writing */

int change_word_on_stick; /* rule 1: seen once in this program's life, it stays seen (a phone session takes the stick away) */

static void change_look_at_the_stick(void)
{
    wch path[PATH_CAP];
    if (change_word_on_stick || !path_stick[0]) return;
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\write.txt");
    if (path_exists(path)) {
        change_word_on_stick = 1;
        log_line("change: the stick holds RIDGE\\write.txt: lines that change memory are carried out, under their rules");
    }
}

static void writing_close(void)
{
    if (writing.handle && os.CloseHandle) os.CloseHandle(writing.handle);
    writing.handle = NULL;
    writing.id = 0;
}

static HANDLE writing_open(u32 id, const wch *name)
{
    if (writing.handle && writing.id == id) return writing.handle;
    writing_close();
    if (!os.OpenProcess) return NULL;
    writing.handle = os.OpenProcess(ACCESS_TO_WRITE, 0, id);
    if (!writing.handle) {
        writing.handle = os.OpenProcess(0, 0, id); /* as the unit's documentation asks for */
        if (writing.handle) log_line("change: %w (%08x) opened with no access asked for, not with %x", name, id, ACCESS_TO_WRITE);
    }
    if (!writing.handle) {
        log_line("change: %w (%08x) could not be opened for writing, error %u", name, id, os.GetLastError ? os.GetLastError() : 0);
        return NULL;
    }
    writing.id = id;
    return writing.handle;
}

/* ---- the record of what was changed (rule 7) ---- */

/* A name the record can hold and give back unchanged: plain letters, no blanks, and short enough. */
static int name_fits(const wch *name)
{
    i32 n = 0;
    for (; name[n]; n++)
        if (name[n] < 0x21 || name[n] > 0x7E || n >= CHANGE_NAME - 1) return 0;
    return n > 0;
}

/* The whole record as text: a first line with the number of this write, a line for each word,
 * and a last line with the number of words and the checksum of everything before it. */
static i32 record_build(char *text, i32 cap, u32 sequence)
{
    i32 i, n = fmt(text, cap, RECORD_HEAD "%08x\r\n", sequence);
    for (i = 0; i < changed_count; i++)
        n += fmt(text + n, cap - n, "%08x %08x %08x %08x %08x %08x %08x %08x %08x %w\r\n", changed[i].process_id, (u32)changed[i].address,
                 changed[i].before, changed[i].after, changed[i].also, (u32)changed[i].stretch, (u32)changed[i].run, changed[i].run_shape,
                 changed[i].run_sum, changed[i].name);
    n += fmt(text + n, cap - n, "end %08x %08x\r\n", (u32)changed_count, crc32_update(0, text, (uptr)n));
    return n;
}

/* Exactly eight hexadecimal digits. */
static int hex8(const char **p, u32 *out)
{
    u32 v = 0;
    i32 i;
    for (i = 0; i < 8; i++) {
        char c = (*p)[i];
        if (c >= '0' && c <= '9') v = v * 16 + (u32)(c - '0');
        else if (c >= 'a' && c <= 'f') v = v * 16 + (u32)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v = v * 16 + (u32)(c - 'A' + 10);
        else return 0;
    }
    *p += 8;
    *out = v;
    return 1;
}

static int text_is(const char **p, const char *word)
{
    i32 i;
    for (i = 0; word[i]; i++)
        if ((*p)[i] != word[i]) return 0;
    *p += i;
    return 1;
}

/* Is what a record says of a word's run a thing this program writes? No run at all; or a run of one to
 * CHANGE_WORDS numbers that begins at a multiple of four, of which the line changed some and no number
 * beyond its end, and the word itself is one of those it changed. */
static int run_fits(uptr address, uptr run, u32 shape, u32 sum)
{
    u32 count = shape & 0xFFu, marks = shape >> 8, k;
    if (!run) return !shape && !sum;
    if ((run & 3) || count < 1 || count > CHANGE_WORDS || !marks || (marks >> count) || address < run || ((address - run) & 3)) return 0;
    k = (u32)((address - run) / 4);
    return k < count && ((marks >> k) & 1u);
}

/* Read a record back from its text. Every byte has to be as record_build makes it, the number of
 * words and the checksum have to agree, and nothing may follow the last line. 1 when it is whole.
 * A record as an earlier version wrote it is read too: the words of version 0.5.0 have no stretch
 * on record, and those of versions 0.5.1 and 0.6.0 no run. */
static int record_parse(const char *text, i32 n, Changed *out, i32 *count, u32 *sequence)
{
    const char *p = text, *line;
    u32 said = 0, crc = 0, address = 0, stretch = 0, run = 0;
    i32 k, words = 0;
    int before = 0, second = 0;
    if (!text_is(&p, RECORD_HEAD)) {
        if (text_is(&p, RECORD_HEAD_2)) second = 1;
        else if (text_is(&p, RECORD_HEAD_BEFORE)) before = 1;
        else return 0;
    }
    if (!hex8(&p, sequence) || !text_is(&p, "\r\n")) return 0;
    for (;;) {
        line = p;
        if (text_is(&p, "end ")) break;
        if (words >= CHANGE_KEPT) return 0;
        if (!hex8(&p, &out[words].process_id) || !text_is(&p, " ") || !hex8(&p, &address) || !text_is(&p, " ") ||
            !hex8(&p, &out[words].before) || !text_is(&p, " ") || !hex8(&p, &out[words].after) || !text_is(&p, " ") ||
            !hex8(&p, &out[words].also) || !text_is(&p, " "))
            return 0;
        stretch = 0;
        if (!before && (!hex8(&p, &stretch) || !text_is(&p, " "))) return 0;
        if (stretch & (PAGE - 1)) return 0; /* a stretch is set aside at the start of a page */
        run = 0;
        out[words].run_shape = out[words].run_sum = 0;
        if (!before && !second &&
            (!hex8(&p, &run) || !text_is(&p, " ") || !hex8(&p, &out[words].run_shape) || !text_is(&p, " ") || !hex8(&p, &out[words].run_sum) ||
             !text_is(&p, " ")))
            return 0;
        if (!run_fits((uptr)address, (uptr)run, out[words].run_shape, out[words].run_sum)) return 0;
        out[words].run = (uptr)run;
        out[words].with_the_plane = 0; /* not on record: a later start puts such a word back with the rest */
        out[words].stretch = (uptr)stretch;
        out[words].address = (uptr)address;
        for (k = 0; *p >= 0x21 && *p <= 0x7E && k < CHANGE_NAME - 1; k++) out[words].name[k] = (wch)(u8)*p++;
        out[words].name[k] = 0;
        if (!k || !text_is(&p, "\r\n") || !out[words].process_id || (address & 3)) return 0;
        words++;
    }
    if (!hex8(&p, &said) || !text_is(&p, " ") || !hex8(&p, &crc) || !text_is(&p, "\r\n")) return 0;
    if (p != text + n || said != (u32)words || crc != crc32_update(0, text, (uptr)(line - text))) return 0;
    *count = words;
    return 1;
}

/* The record on storage: written whole into the file that does not hold the newest record,
 * pushed down, and read back. 0 when it could not be; the newest whole record on storage is then
 * still the one before. */
static int record_write(void)
{
    static char text[RECORD_TEXT], back[RECORD_TEXT];
    int which = record_last == 0 ? 1 : 0, good = 1;
    HANDLE file;
    i32 n;
    if (record_state != 1) return 0;
    n = record_build(text, (i32)sizeof text, record_sequence + 1);
    file = changes_create(which);
    if (file == BAD_HANDLE) {
        log_line("change: the record of changed words could not be made in the data folder");
        return 0;
    }
    if (!file_write(file, text, (u32)n)) good = 0;
    if (os.FlushFileBuffers && !os.FlushFileBuffers(file)) good = 0;
    file_close(file);
    if (good && (changes_load(which, back, (i32)sizeof back) != n || memcmp(back, text, (uptr)n) != 0)) good = 0;
    if (!good) {
        log_line("change: the record of changed words was not written whole in the data folder");
        return 0;
    }
    record_sequence++;
    record_last = which;
    return 1;
}

/* What earlier starts left on record, read in once, before this start writes anything: so that
 * "restore" works in a start that changed nothing itself, and so that no start writes a record
 * over another's. Of two whole files the one written last counts. */
static void record_load(void)
{
    static char text[RECORD_TEXT];
    static Changed read_in[2][CHANGE_KEPT];
    i32 counts[2] = {0, 0}, n;
    u32 sequences[2] = {0, 0};
    int there[2] = {0, 0}, whole[2] = {0, 0}, which, best = -1;
    if (record_state) return;
    for (which = 0; which < 2; which++) {
        there[which] = changes_there(which);
        if (!there[which]) continue;
        n = changes_load(which, text, (i32)sizeof text);
        whole[which] = n > 0 && n < (i32)sizeof text - 1 && record_parse(text, n, read_in[which], &counts[which], &sequences[which]);
        if (!whole[which]) log_line("change: record file %d in the data folder is there and is not whole (%d bytes)", which + 1, n);
    }
    if (whole[0] && (!whole[1] || sequences[0] > sequences[1])) best = 0;
    else if (whole[1]) best = 1;
    if (best < 0 && (there[0] || there[1])) {
        record_state = -1;
        log_line("change: THE RECORD OF CHANGED WORDS IS THERE AND CANNOT BE READ: nothing is changed and nothing is put back by this program; "
                 "a restart of the unit puts back whatever was changed");
        return;
    }
    record_state = 1;
    record_last = best;
    if (best < 0) return;
    memcpy(changed, read_in[best], sizeof changed);
    changed_count = counts[best];
    record_sequence = sequences[best];
    if (changed_count) log_line("change: an earlier start left a record of %d changed words", changed_count);
}

static i32 record_find(u32 process_id, uptr address)
{
    i32 i;
    for (i = 0; i < changed_count; i++)
        if (changed[i].process_id == process_id && changed[i].address == address) return i;
    return -1;
}

/* A word whose program is no longer running went with it. Entries of such programs are taken off
 * the record before anything else is done with it, so that what a restart of the unit has undone
 * does not fill the record. Not when the list of programs was full: then nothing is known of the
 * programs beyond its end. */
static void record_prune(void)
{
    i32 i = 0, n = programs(), gone = 0, k;
    if (record_state != 1 || !changed_count || n <= 0 || process_list_more) return;
    while (i < changed_count) {
        int runs = 0;
        for (k = 0; k < n; k++)
            if (processes[k].process_id == changed[i].process_id && wstr_eq_nocase(base_name(processes[k].exe), changed[i].name)) runs = 1;
        if (runs) {
            i++;
            continue;
        }
        log_line("change: %w (%08x) is no longer running: its word at %P went with it and is off the record", changed[i].name, changed[i].process_id,
                 changed[i].address);
        changed[i] = changed[--changed_count];
        gone++;
    }
    if (gone) record_write();
}

/* Rule 7, before the first write of a line: every word the line is to change goes on record, all
 * at once, and the record is written. A word that is on record already as this program's keeps
 * what stood there first; while the write is under way the record says both what it holds and
 * what it may come to hold. 1: on record. 0: the record has no room for the line. -1: the record
 * could not be written; then nothing has changed in memory either. `room`: how many words the
 * record may hold when this is done; a line leaves room for the words of the proof, so that a
 * full record can never keep the proof, and with it "restore", from being made. */
static int plane_needed; /* a line "needs plane N" of the plan in hand held (planes.inc): what is changed from here on goes back when the plane does */

static int record_intents(u32 process_id, const wch *name, const uptr *addresses, const uptr *stretches, const u32 *expects, const u32 *puts,
                          i32 count, i32 room, const uptr *runs, const u32 *shapes, const u32 *sums)
{
    static Changed kept[CHANGE_KEPT];
    i32 kept_count = changed_count, fresh = 0, i, at;
    for (i = 0; i < count; i++)
        if (record_find(process_id, addresses[i]) < 0) fresh++;
    if (changed_count + fresh > room) return 0;
    memcpy(kept, changed, sizeof kept);
    for (i = 0; i < count; i++) {
        at = record_find(process_id, addresses[i]);
        if (at >= 0 && (changed[at].after == expects[i] || changed[at].also == expects[i]) &&
            !(stretches && stretches[i] && changed[at].stretch && changed[at].stretch != stretches[i])) {
            changed[at].after = expects[i];
            changed[at].also = puts[i];
            if (stretches && stretches[i]) changed[at].stretch = stretches[i]; /* it has shown itself again just now */
            if (runs && runs[i]) {
                /* And so has the run it is part of: the one this line found is the one the way back looks for. */
                changed[at].run = runs[i];
                changed[at].run_shape = shapes[i];
                changed[at].run_sum = sums[i];
            }
            continue; /* and it stays what it was: a word that was on record before "needs plane" is no word for the plane */
        }
        /* New to the record; or on record with a number the word no longer holds, which the
         * program itself has written over since; or on record from a stretch that is another one
         * now, so that the word on record went with its stretch (rule 7): what stands there now is
         * what is put back. */
        if (at < 0) at = changed_count++;
        changed[at].process_id = process_id;
        changed[at].address = addresses[i];
        changed[at].before = expects[i];
        changed[at].after = puts[i];
        changed[at].also = puts[i];
        changed[at].stretch = stretches ? stretches[i] : 0;
        changed[at].run = runs ? runs[i] : 0;
        changed[at].run_shape = runs && runs[i] ? shapes[i] : 0;
        changed[at].run_sum = runs && runs[i] ? sums[i] : 0;
        changed[at].with_the_plane = plane_needed;
        wstr_copy(changed[at].name, countof(changed[at].name), name);
    }
    if (!record_write()) {
        memcpy(changed, kept, sizeof changed);
        changed_count = kept_count;
        return -1;
    }
    return 1;
}

/* After a write, in memory only: what the word holds now. One that holds what stood there first is
 * off the record; so is one that holds a number this program never wrote, which is the program's
 * own again. */
static void record_settle(u32 process_id, uptr address, u32 holds)
{
    i32 at = record_find(process_id, address);
    if (at < 0) return;
    if (holds != changed[at].before && (holds == changed[at].after || holds == changed[at].also))
        changed[at].after = changed[at].also = holds;
    else
        changed[at] = changed[--changed_count];
}

/* ---- one word ---- */

/* The system's answer about the page an address lies in, taken only in the form copy.c knows. */
static int word_page(HANDLE process, uptr address, MEMORY_INFO *info)
{
    uptr page = address & ~(uptr)(PAGE - 1), end, got;
    if (!os.VirtualQueryEx) return 0;
    memset(info, 0, sizeof *info);
    got = os.VirtualQueryEx(process, (const void *)page, info, sizeof *info);
    end = (uptr)info->base + info->size;
    return got >= sizeof *info && (uptr)info->base <= page && info->size >= PAGE && !(info->size & (PAGE - 1)) && (end == 0 || end > page);
}

static int word_get(HANDLE process, uptr address, u32 *value)
{
    uptr done = 0;
    u32 v = 0;
    if (!os.ReadProcessMemory || !os.ReadProcessMemory(process, (const void *)address, &v, 4, &done) || done != 4) return 0;
    *value = v;
    return 1;
}

/* Rule 4: is the stretch of memory that was set aside at `base` in that program the program's
 * alone, as far as the system shows? Every part of the stretch is asked about. The verdict for
 * the stretch asked about last is kept: the words of one place lie in one stretch.
 *
 * `shown`: the record says that this very stretch showed itself to be the program's own when the
 * word at `address` was changed (rule 7). Then a stretch of which every page is in use by now is
 * taken for what it showed then. Whatever a page that is only set aside says now still decides:
 * a stretch that says it is a view of a file or a part of a program file is not written into. */
static struct {
    u32 id;
    uptr base;
    int shown;
    int verdict;
} stretch_asked;

/* Rule 4, what "know NAME" remembers: every stretch of a program it has looked through, by the
 * program, where the stretch was set aside and how far it reached when it was first seen, and
 * what the stretch has said of itself in the looks so far:
 *
 *   SAID_OWN      a page of it that was only set aside said that it is the program's own, and no
 *                 page of it has said otherwise
 *   SAID_NOTHING  it was in use to its last page at every look
 *   SAID_OTHER    a page of it said that it is something else (a view of a file, a part of a
 *                 program file, a kind this program does not know); or it was found to reach
 *                 further or less far than before; or a look that came to its end did not find
 *                 it again. Nothing at that address is taken on trust again in this life of
 *                 this program, whatever lies there later.
 *
 * A stretch that no look has seen is not in the table, and nothing is taken on trust of it. The
 * table lives as long as this program does.
 *
 * The limit of this, said plainly: a stretch is known again by where it begins and how far it
 * reaches. One that was given back, with another of the same size set aside at the very same
 * address between two looks or between the last look and the change, would be taken for the
 * first (decision D-080; the same limit as D-076 for the way back). */
#define SEEN_MOST 4096 /* the home screen program alone has more than a thousand stretches (its maps, T-0014) */
enum { SAID_OWN = 1, SAID_NOTHING, SAID_OTHER };
static struct {
    u32 id;
    uptr base, size;
    u32 look; /* the number of the look that saw it last */
    u8 said;
} seen[SEEN_MOST];
static i32 seen_count;
static u32 look_number; /* counts the looks: each program looked through is one */

static i32 seen_find(u32 process_id, uptr base)
{
    i32 i;
    for (i = 0; i < seen_count; i++)
        if (seen[i].id == process_id && seen[i].base == base) return i;
    return -1;
}

/* What the last look through a program learned of it as a whole: how far its own file reaches in
 * memory (the end of the last stretch, below where libraries lie, that showed itself to be part
 * of a program file), and whether the look came to the end of the programs' part. On the unit the
 * page that holds a program's header is not in memory (its maps), so the header cannot say. */
#define LOOKED_MOST 16
static struct {
    u32 id;
    uptr file_to;
    int whole;
} looked[LOOKED_MOST];
static i32 looked_count;

static i32 looked_find(u32 process_id)
{
    i32 i;
    for (i = 0; i < looked_count; i++)
        if (looked[i].id == process_id) return i;
    return -1;
}

/* Rule 4, the last way: what the line in hand says its numbers are part of ("object LIBRARY DISTANCE",
 * once or twice). An object of a library's class is known by the address of its table of functions,
 * which is the object's first word. A line says where such a word stands, counted from the first of
 * its numbers: DISTANCE bytes ahead of it (the numbers are part of that object), or, with a minus
 * sign, DISTANCE bytes behind it (an object of the library is part of the same thing the numbers
 * are part of, and follows them). A line may say two such things: the numbers of each place have
 * to bear out one of them (the phone program keeps the area of the phone picture in two things of
 * two shapes). given: how many the line says. behind: the word stands behind the first number.
 * place: where the numbers of the place in hand begin. count: how many numbers the line has.
 * said: the place the log has a line about. */
#define OBJECT_CLAIMS 2
static struct {
    int given, behind[OBJECT_CLAIMS];
    wch library[OBJECT_CLAIMS][CHANGE_NAME];
    u32 distance[OBJECT_CLAIMS];
    i32 count;
    uptr place, said;
    /* A line with "class LIBRARY OFFSET DISTANCE" says one thing, and says it exactly: the word ahead of the numbers
     * holds the address of the table of functions that lies `offset` bytes into the library. exact: the line is such
     * a line. table: that address, once the library has been found in the program (0 until then). */
    int exact;
    u32 offset, table;
} object;

/* What the search of a line with "class" met besides its places (rule 3, the last paragraph). */
static struct {
    u32 passed_pages, passed_runs; /* pages in use in runs longer than CLASS_RUN_MOST, and how many such runs */
    u32 elsewhere;                 /* places where the numbers stand in something that is no object of the class */
    u32 untold;                    /* places of which it could not be asked or read */
} class_search;

/* Do the numbers at `where` stand in an object of the line's class? The word `distance` bytes ahead of them, and the
 * first of them, each in a page in use that the program can write, both of one stretch; and the word holds exactly
 * the address of the class's table of functions. 1 yes, 0 no, -1 it could not be asked or read. */
static int class_stands(HANDLE process, uptr where)
{
    MEMORY_INFO first, word;
    uptr at;
    u32 holds = 0;
    if (!object.exact || !object.table || where < PROGRAMS_FROM + object.distance[0]) return 0;
    at = where - object.distance[0];
    if (!word_page(process, where, &first) || !word_page(process, at, &word)) return -1;
    if (first.state != STATE_IN_USE || !plain(first.protection) || !writable(first.protection) || first.kind != KIND_OWN) return 0;
    if (word.state != STATE_IN_USE || !plain(word.protection) || !writable(word.protection) || word.kind != KIND_OWN ||
        (uptr)word.allocation_base != (uptr)first.allocation_base)
        return 0;
    if (!word_get(process, at, &holds)) return -1;
    return holds == object.table;
}

/* Why one thing the line says of its numbers does not hold for the place in hand; NULL when it
 * holds. *table: the address found. *library: where the library lies. */
static const char *object_claim(HANDLE process, u32 process_id, uptr base, i32 which, u32 *table, Search *library)
{
    MEMORY_INFO info;
    uptr at = object.behind[which] ? object.place + object.distance[which] : object.place - object.distance[which];
    library->wanted = object.library[which];
    library->base = 0;
    library->size = 0;
    *table = 0;
    if (!object.distance[which] || (at & 3) || (object.behind[which] ? at <= object.place : at >= object.place || at < base))
        return "the word that is to hold the address of a table of functions would lie outside the stretch";
    if (!word_page(process, at, &info) || info.state != STATE_IN_USE || !plain(info.protection) || !writable(info.protection) ||
        info.kind != KIND_OWN || (uptr)info.allocation_base != base)
        return "the word that is to hold the address of a table of functions is not in a page in use of the same stretch";
    if (!word_get(process, at, table)) return "the word that is to hold the address of a table of functions cannot be read";
    module_list(process_id, match_module, library);
    if (!library->base || !library->size) return "that library is not among the libraries the system lists for the program";
    if (library->base < LIBRARIES_FROM) return "what the system lists under that name does not lie where libraries lie";
    if ((*table & 3) || *table < library->base || *table - library->base >= library->size) return "the word named holds no address inside that library";
    if (object.exact && (object.offset >= library->size || *table != (u32)library->base + object.offset))
        return "the word named does not hold the address of the table of functions of the line's class";
    return NULL;
}

/* Is the word at `address`, in the stretch set aside at `base`, part of what the line says its
 * numbers are part of? What has to hold is in rule 4. Says why not, once for a place. */
static int object_shows(HANDLE process, u32 process_id, uptr base, uptr address)
{
    Search library;
    u32 table = 0;
    const char *why = NULL, *first_why = NULL;
    int first = object.said != object.place;
    i32 l = looked_find(process_id), which = 0;
    if (!object.given || !object.place || address < object.place) return 0;
    library.wanted = object.library[0];
    library.base = 0;
    library.size = 0;
    if (l < 0 || !looked[l].whole) {
        why = "the program has not been looked through to its end in this run, so that it is not known how far its own file reaches in memory";
    } else if (!looked[l].file_to) {
        why = "the look through the program found no part of the program's own file, so that it is not known how far that file reaches in memory";
    } else if (base < looked[l].file_to) {
        why = "the stretch does not lie behind the program's own file as it lies in memory";
    } else {
        /* One of the things the line says has to hold for this place. */
        for (which = 0; which < object.given; which++) {
            why = object_claim(process, process_id, base, which, &table, &library);
            if (!why) break;
            if (!first_why) first_why = why;
        }
        if (why) {
            why = first_why;
            which = 0;
        }
    }
    if (first) {
        object.said = object.place;
        if (why)
            log_line("change: the numbers at %P are not taken for part of an object of %w: %s%s", object.place, object.library[which], why,
                     object.given > 1 ? " (and what else the line says of them does not hold either)" : "");
        else
            log_line("change: every page of the stretch set aside at %P is in use and it was never seen to show what it is; the numbers at %P are "
                     "part of an object of %w: %x bytes %s them stands %08x, an address inside that library as the program has it loaded "
                     "(%P, %x bytes): the stretch is taken to hold what the program makes while it runs (rule 4, the last way)%s", base, object.place,
                     object.library[which], object.distance[which], object.behind[which] ? "behind the first of" : "ahead of", table, library.base,
                     library.size, object.exact ? "; it is the address of the table of functions of the line's class, and no other would do" : "");
    }
    return !why;
}

static int stretch_is_private(HANDLE process, u32 process_id, uptr base, uptr address, int shown)
{
    MEMORY_INFO info;
    uptr at = base, reached = base;
    u32 parts = 0, aside = 0;
    const char *why = NULL;
    i32 k;
    int by_object = 0;
    if (base && stretch_asked.id == process_id && stretch_asked.base == base && stretch_asked.shown == shown) return stretch_asked.verdict;
    if (!base || (base & (PAGE - 1)) || base > address || base < PROGRAMS_FROM) why = "the system names no stretch that it was set aside with";
    while (!why) {
        uptr got, end;
        memset(&info, 0, sizeof info);
        got = os.VirtualQueryEx(process, (const void *)at, &info, sizeof info);
        end = (uptr)info.base + info.size;
        if (got < sizeof info || (uptr)info.base > at || info.size < PAGE || (info.size & (PAGE - 1)) || end <= at) {
            /* No answer. The unit answers about every address, free ones too (its maps), so a stretch
             * ends with an answer that names another stretch or none. Where there is no answer, what
             * lies behind it is not known, and may be the page that says what the stretch is. */
            why = parts ? "the system gives no answer about a part of its stretch" : "the system gives no answer this program can use about its stretch";
            break;
        }
        if ((uptr)info.allocation_base != base) {
            if (!parts) why = "the system does not know its stretch by the start it named";
            break; /* the stretch ends here */
        }
        if (++parts > STRETCH_PARTS) {
            why = "its stretch has more parts than this program looks through";
        } else if (info.state == STATE_IN_USE && info.kind == KIND_OWN) {
            /* a page in use: says nothing either way on the unit */
        } else if (info.state == STATE_SET_ASIDE && info.kind == KIND_OWN) {
            aside++;
        } else if (info.state == STATE_SET_ASIDE && info.kind == KIND_VIEW_OF_A_FILE) {
            why = "its stretch is a view of a file, which other programs may share";
        } else if (info.state == STATE_SET_ASIDE && info.kind == KIND_OF_A_PROGRAM_FILE) {
            why = "its stretch is part of a program file";
        } else {
            why = "a part of its stretch is of a kind this program does not know";
        }
        reached = end;
        if (end >= LIBRARIES_FROM) break;
        at = end;
    }
    if (!why && reached <= address) why = "its stretch was not looked through as far as the word";
    if (!why && !aside) {
        uptr extent = reached - base;
        k = shown ? -1 : seen_find(process_id, base);
        if (shown)
            log_line("change: every page of the stretch set aside at %P is in use now; the word at %P was changed in it under rule 4, and the "
                     "stretch is on record with the word", base, address);
        else if (k >= 0 && seen[k].said == SAID_OWN && seen[k].size == extent)
            log_line("change: every page of the stretch set aside at %P is in use now; it showed itself to be the program's own when the program was "
                     "looked through earlier in this run, at the same address and reaching as far (%P bytes)", base, seen[k].size);
        else if (k >= 0 && seen[k].said == SAID_OWN)
            why = "no page of its stretch is only set aside, and it does not reach as far as when it showed itself: it is not taken for the same stretch";
        else if (k >= 0 && seen[k].said == SAID_OTHER)
            why = "no page of its stretch is only set aside, and a stretch at this address has said that it is something else, or has changed, since "
                  "the program was first looked through";
        else if (k >= 0 && seen[k].size == extent && object_shows(process, process_id, base, address))
            by_object = 1; /* in use to its last page at every look, and what stands there bears the line out: said in the log there */
        else if (k < 0 && object.given)
            why = "no page of its stretch is only set aside, and no look through the program has seen this stretch in this run: what the line says of "
                  "its numbers is not gone by";
        else
            why = "no page of its stretch is only set aside, so that it cannot be told from a view of a file";
    }
    if (why) log_line("change: the memory at %P was set aside at %P, and %s: nothing is written there", address, base, why);
    /* A verdict that rests on what stands in front of one place holds for that place alone: it is not kept. */
    stretch_asked.id = by_object ? 0 : process_id;
    stretch_asked.base = base;
    stretch_asked.shown = shown;
    stretch_asked.verdict = !why;
    return !why;
}

/* What has to hold of a word of a program of the car before anything is written (rules 3 and 4):
 * its address, its page and the stretch the page was set aside with by the system's own answers,
 * and the number it holds. Said in the log when it does not hold. *stretch: where that stretch
 * begins, for the look right before the write. */
static int word_as_expected(HANDLE process, u32 process_id, uptr address, u32 expect, uptr *stretch)
{
    MEMORY_INFO info;
    u32 seen = 0;
    *stretch = 0;
    if (address & 3) {
        log_line("change: %P is not a multiple of four: nothing is written", address);
        return 0;
    }
    if (address < PROGRAMS_FROM || address >= LIBRARIES_FROM) {
        log_line("change: %P is not in the part of the addresses a program has for itself: nothing is written", address);
        return 0;
    }
    if (!word_page(process, address, &info)) {
        log_line("change: the system gives no answer this program can use about the page of %P: nothing is written", address);
        return 0;
    }
    if (info.state != STATE_IN_USE || !plain(info.protection) || info.kind != KIND_OWN) {
        log_line("change: the page of %P is not in use and of an ordinary kind (state %x, protection %x, kind %x): nothing is written", address,
                 info.state, info.protection, info.kind);
        return 0;
    }
    if (!writable(info.protection)) {
        log_line("change: the page of %P is one the program cannot write itself (protection %x): code and constants of a program of the car "
                 "are not changed by this version", address, info.protection);
        return 0;
    }
    if (!stretch_is_private(process, process_id, (uptr)info.allocation_base, address, 0)) return 0;
    if (!word_get(process, address, &seen)) {
        log_line("change: the word at %P cannot be read: nothing is written", address);
        return 0;
    }
    if (seen != expect) {
        log_line("change: the word at %P is %08x, not the %08x that is expected: nothing is written", address, seen, expect);
        return 0;
    }
    *stretch = (uptr)info.allocation_base;
    return 1;
}

/* What became of one word. */
enum {
    W_DONE,      /* it holds what was put there */
    W_PAGE,      /* its page is no longer what it was when it was looked at: nothing was written */
    W_UNREAD,    /* it could not be read: nothing was written */
    W_DIFFERS,   /* it held another number than expected: nothing was written */
    W_REFUSED,   /* the system refused the write, and the word holds what it held */
    W_LIED,      /* the system said it wrote, and the word holds what it held */
    W_OTHER,     /* after the write it holds a third number */
    W_LOST,      /* after the write it cannot be read */
    W_NOT_OPENED /* (code, in the copy) the system did not open the page: nothing was written */
};

/* The look right before a write, and nothing else: the page still in use, still one the program
 * can write, still of the stretch that was looked through, and the word still what is expected.
 * It writes no line and touches no file. */
static int word_still(HANDLE process, uptr address, uptr stretch, u32 expect, u32 *holds)
{
    MEMORY_INFO info;
    if (!word_page(process, address, &info) || info.state != STATE_IN_USE || !plain(info.protection) || !writable(info.protection) ||
        info.kind != KIND_OWN || (uptr)info.allocation_base != stretch)
        return W_PAGE;
    if (!word_get(process, address, holds)) return W_UNREAD;
    return *holds == expect ? W_DONE : W_DIFFERS;
}

/* The one place where a word is written into a program of the car (rules 3, 4 and 5): looked at,
 * written in one call, read back. Between the look and the write there is nothing. *holds: what
 * the word holds afterwards, where that is known. *error: the system's word for a refusal. */
static int data_word_write(HANDLE process, uptr address, uptr stretch, u32 expect, u32 put, u32 *holds, u32 *error)
{
    uptr done = 0;
    u32 back = 0;
    int wrote, looked;
    *holds = expect;
    *error = 0;
    looked = word_still(process, address, stretch, expect, holds);
    if (looked != W_DONE) return looked;
    wrote = os.WriteProcessMemory(process, (void *)address, &put, 4, &done) && done == 4;
    if (!wrote) *error = os.GetLastError ? os.GetLastError() : 0;
    if (!word_get(process, address, &back)) return W_LOST;
    *holds = back;
    if (back == put) return W_DONE;
    if (back == expect) return wrote ? W_LIED : W_REFUSED;
    return W_OTHER;
}

/* What a write gave, as a line of the log. Written after the words of a place have been written. */
static void word_said(const wch *name, u32 process_id, uptr address, u32 expect, u32 put, int result, u32 holds, u32 error)
{
    switch (result) {
    case W_DONE: log_line("change: %w (%08x) at %P: %08x became %08x", name, process_id, address, expect, put); break;
    case W_PAGE: log_line("change: the page of %P is no longer what it was when it was looked at: nothing is written there", address); break;
    case W_UNREAD: log_line("change: the word at %P cannot be read: nothing is written", address); break;
    case W_DIFFERS: log_line("change: the word at %P is %08x, not the %08x that is expected: nothing is written", address, holds, expect); break;
    case W_REFUSED: log_line("change: the write at %P did not go through, error %u; the word holds %08x as before", address, error, holds); break;
    case W_LIED:
        log_line("change: the word at %P reads back as %08x after %08x was written: it is not counted as changed", address, holds, put);
        break;
    case W_OTHER:
        log_line("change: THE WORD AT %P HOLDS %08x AFTER %08x WAS WRITTEN OVER %08x: the program has written it itself in the meantime; "
                 "it is the program's own again, left alone and off the record", address, holds, put, expect);
        break;
    case W_NOT_OPENED: log_line("change: the system does not open the page of %P for writing, error %u: nothing is written", address, error); break;
    default: log_line("change: THE WORD AT %P CANNOT BE READ BACK after %08x was written over %08x: it stays on record", address, put, expect); break;
    }
}

/* ---- the proof (rule 6) ---- */

/* A word of the copy that was started to be changed: its page by the system's own answer, in use,
 * of the kind asked for (one the copy can write, or one it cannot), and the number it holds. */
static int copy_word_as_expected(HANDLE process, uptr address, u32 expect, int code, MEMORY_INFO *info)
{
    u32 seen = 0;
    int right;
    if (address & 3) {
        log_line("change: the copy's word at %P is not at a multiple of four: nothing is written there", address);
        return 0;
    }
    if (!word_page(process, address, info)) {
        /* No numbers are printed for an answer that was not given. */
        log_line("change: the system gives no answer about the copy's page of %P (a program that has ended is not answered for)", address);
        return 0;
    }
    right = info->state == STATE_IN_USE && plain(info->protection) && info->kind == KIND_OWN;
    if (right) right = code ? !writable(info->protection) : writable(info->protection);
    if (!right) {
        log_line("change: the copy's page of %P is not what it should be (state %x, protection %x, kind %x)", address, info->state, info->protection,
                 info->kind);
        return 0;
    }
    if (!word_get(process, address, &seen) || seen != expect) {
        log_line("change: the copy's word at %P is %08x, not the %08x it should hold", address, seen, expect);
        return 0;
    }
    return 1;
}

/* The instruction of the copy: its page opened for the one write, the processor told, the page
 * closed to exactly what it was and looked at afterwards. *closed: 0 when the page is not what it
 * was afterwards. *told: 0 when the system said no to telling the processor. */
static int code_written_as_it_stood; /* the last write of the copy's instruction went into a page the system had not opened */

static int copy_code_write(HANDLE process, uptr address, u32 expect, u32 put, u32 *holds, u32 *error, int *closed, int *told)
{
    MEMORY_INFO info, after;
    uptr page = address & ~(uptr)(PAGE - 1), done = 0;
    u32 was = 0, ignored = 0, back = 0;
    int wrote;
    *holds = expect;
    *error = 0;
    *closed = 1;
    *told = 1;
    code_written_as_it_stood = 0;
    memset(&after, 0, sizeof after);
    if (!copy_word_as_expected(process, address, expect, 1, &info)) return W_PAGE;
    if (!os.VirtualProtectEx(process, (void *)page, PAGE, PAGE_OPEN, &was)) {
        u32 refused = os.GetLastError ? os.GetLastError() : 0;
        *error = refused;
        /* A system that says no may have opened the page all the same: it is looked at, and closed if it is open.
         * Where the system gives no answer about the page now, nothing more is done with it. */
        if (!word_page(process, address, &after)) {
            log_line("change: the system gives no answer about the copy's page of %P after it refused to open it: nothing is written", address);
            return W_NOT_OPENED;
        }
        if (after.protection != info.protection) {
            os.VirtualProtectEx(process, (void *)page, PAGE, info.protection, &ignored);
            *closed = word_page(process, address, &after) && after.protection == info.protection;
            if (!*closed)
                log_line("change: THE COPY'S PAGE OF %P COULD NOT BE CLOSED AGAIN: it was %x before, and the system says %x now", address,
                         info.protection, after.protection);
            return W_NOT_OPENED;
        }
        /* The page stands as it was. The one write is tried into it as it stands: a system may take
         * a write into a page of code that it does not open, for the sake of its own tools. This is
         * the copy of this program and nothing else; what comes of it is read back like any write. */
        log_line("change: the system did not open the copy's page of %P (error %u); the one write is tried into the page as it stands", address, refused);
        code_written_as_it_stood = 1;
        if (!word_get(process, address, &back) || back != expect) {
            log_line("change: the copy's word is not what it was a moment ago: nothing is written");
            return W_NOT_OPENED;
        }
        wrote = os.WriteProcessMemory(process, (void *)address, &put, 4, &done) && done == 4;
        /* *error keeps the system's word for not opening the page: that is what the line about this word names. */
        if (!wrote) log_line("change: the system did not take that write either, error %u", os.GetLastError ? os.GetLastError() : 0);
        *closed = word_page(process, address, &after) && after.protection == info.protection;
        if (!*closed)
            log_line("change: THE COPY'S PAGE OF %P IS NOT WHAT IT WAS: it was %x before, and the system says %x now", address, info.protection,
                     after.protection);
        if (!word_get(process, address, &back)) return wrote ? W_LOST : W_NOT_OPENED;
        *holds = back;
        /* The processor is told whenever the word has changed, whatever the system said of the write. */
        if (back != expect) *told = os.FlushInstructionCache(process, (const void *)address, 4) != 0;
        if (back == put) return W_DONE;
        if (back == expect) return wrote ? W_LIED : W_NOT_OPENED;
        return W_OTHER;
    }
    wrote = word_get(process, address, &back) && back == expect && os.WriteProcessMemory(process, (void *)address, &put, 4, &done) && done == 4;
    if (!wrote) *error = os.GetLastError ? os.GetLastError() : 0;
    *told = os.FlushInstructionCache(process, (const void *)address, 4) != 0;
    os.VirtualProtectEx(process, (void *)page, PAGE, info.protection, &ignored);
    /* What the system says of the page now decides, whatever it said of the call. */
    *closed = word_page(process, address, &after) && after.protection == info.protection;
    if (!*closed)
        log_line("change: THE COPY'S PAGE OF %P COULD NOT BE CLOSED AGAIN: it was %x before, and the system says %x now", address, info.protection,
                 after.protection);
    (void)was;
    if (!word_get(process, address, &back)) return W_LOST;
    *holds = back;
    if (back == put) return W_DONE;
    if (back == expect) return wrote ? W_LIED : W_REFUSED;
    return W_OTHER;
}

static void prove_once(void)
{
    static const wch *copy_name = L"copy-of-this-program";
    const char *saw;
    HANDLE started = NULL, process;
    MEMORY_INFO info;
    uptr numbers = proof_block_address(), at[3], done;
    u32 id = 0, ended = 0, began, wrote_at = 0, took = 0, seen[PROOF_WORDS], holds = 0, error = 0;
    u32 expects[3] = {PROOF_FIRST, PROOF_SECOND, PROOF_CODE_BEFORE}, puts[3] = {PROOF_FIRST_PUT, PROOF_SECOND_PUT, PROOF_CODE_AFTER};
    int ready = 0, wrote_data = 0, wrote_code = 0, closed = 1, told = 1, said = 0, result;
    i32 i;
    if (proof.tried) return;
    proof.tried = 1;
    if (!os.WriteProcessMemory || !os.VirtualProtectEx || !os.FlushInstructionCache || !os.VirtualQueryEx || !os.ReadProcessMemory ||
        !os.WaitForSingleObject || !os.GetExitCodeProcess || !os.CloseHandle) {
        log_line("change: the proof cannot be made here: the system lacks a function for it");
        return;
    }
    log_line("change: the proof first: a copy of this program is started that holds four numbers and one instruction to be changed");
    if (!app_start_target(&started, &id) || !started) {
        log_line("change: the copy could not be started: nothing is proven, and nothing is changed in this run");
        return;
    }
    process = writing_open(id, copy_name);
    for (began = os_ticks(); process && !ready && os_ticks() - began < TARGET_READY_MS;) {
        done = 0;
        memset(seen, 0, sizeof seen);
        forget_answers();
        /* Asked about before it is read, like any page of any program. */
        if (page_answer(process, numbers) == 1 && os.ReadProcessMemory(process, (const void *)numbers, seen, sizeof seen, &done) && done == sizeof seen &&
            seen[0] == PROOF_HEAD && seen[1] == PROOF_FIRST && seen[2] == PROOF_SECOND && seen[3] == PROOF_TAIL)
            ready = 1;
        else
            os_sleep(20);
        job_alive();
    }
    forget_answers();
    at[0] = numbers + 4;
    at[1] = numbers + 8;
    at[2] = proof_code_address();
    if (!ready) {
        log_line("change: the copy (%08x) did not show its four numbers within %u ms: nothing is proven", id, TARGET_READY_MS);
    } else if (record_intents(id, copy_name, at, NULL, expects, puts, 3, CHANGE_KEPT, NULL, NULL, NULL) != 1) {
        /* By the very steps a program of the car is changed by: on record first. */
        log_line("change: the copy's three words could not be put on record: nothing is written, and nothing is proven");
    } else {
        log_line("change: the copy (%08x) is ready: its numbers stand at %P and its instruction at %P", id, numbers, at[2]);
        wrote_data = 1;
        for (i = 0; i < 2; i++) {
            result = W_PAGE;
            if (copy_word_as_expected(process, at[i], expects[i], 0, &info))
                result = data_word_write(process, at[i], (uptr)info.allocation_base, expects[i], puts[i], &holds, &error);
            word_said(copy_name, id, at[i], expects[i], puts[i], result, holds, error);
            if (result != W_DONE) wrote_data = 0;
        }
        /* The copy says in its own memory that it saw its numbers change. That is read before its
         * instruction is touched: whatever the unit does with a copy whose code is changed, what
         * the copy saw of its numbers stands. */
        for (began = os_ticks(); wrote_data && !said && os_ticks() - began < TARGET_SAID_MS;) {
            u32 word = 0;
            forget_answers();
            if (page_answer(process, numbers) == 1 && word_get(process, numbers, &word) && word == PROOF_SAW) said = 1;
            else os_sleep(20);
            job_alive();
        }
        forget_answers();
        if (said) log_line("change: the copy says in its own memory that it saw its numbers change, %u ms after they were written", os_ticks() - began);
        else if (wrote_data) log_line("change: the copy did not say within %u ms that it saw its numbers change", TARGET_SAID_MS);
        if (os.WaitForSingleObject(started, 0) == 0) {
            /* Asked without waiting: it is gone. Nothing of it is there to write into. */
            log_line("change: the copy has ended already, before its instruction was touched: its instruction is not written");
            result = W_PAGE;
        } else {
            result = copy_code_write(process, at[2], expects[2], puts[2], &holds, &error, &closed, &told);
            /* The moment counts only if a write was made: not when the page was not what it should be, was not opened, or the write was refused. */
            if (result == W_DONE || result == W_LIED || result == W_OTHER || result == W_LOST) wrote_at = os_ticks();
            word_said(copy_name, id, at[2], expects[2], puts[2], result, holds, error);
        }
        if (result == W_DONE && code_written_as_it_stood)
            log_line("change: the copy's page was not opened, took the write as it stood and %s; the system %s to telling the processor",
                     closed ? "is what it was" : "IS NOT WHAT IT WAS", told ? "said yes" : "SAID NO");
        else if (result == W_DONE)
            log_line("change: the copy's page was opened for that write and %s; the system %s to telling the processor",
                     closed ? "closed again" : "NOT CLOSED AGAIN", told ? "said yes" : "SAID NO");
        wrote_code = result == W_DONE && closed && told;
    }
    writing_close();
    job_alive();
    /* The copy ends by itself: when it has seen both change, or when its time is up. */
    if (os.WaitForSingleObject(started, TARGET_END_MS) != 0) {
        log_line("change: the copy had not ended after %u ms: nothing is proven", TARGET_END_MS);
    } else if (!os.GetExitCodeProcess(started, &ended)) {
        log_line("change: the copy's last word could not be had: nothing is proven");
    } else if (ended < PROOF_ENDED || ended > PROOF_ENDED + 3) {
        log_line("change: the copy ended with code %u, which says nothing about what it saw: nothing is proven", ended);
    } else {
        took = wrote_at ? os_ticks() - wrote_at : 0;
        proof.data = wrote_data && ((ended - PROOF_ENDED) & 1);
        proof.code = wrote_code && ((ended - PROOF_ENDED) & 2) && took <= TARGET_SEEN_MS;
        saw = ended == PROOF_ENDED + 3 ? "it saw its numbers change and its instruction change"
              : ended == PROOF_ENDED + 1 ? "it saw its numbers change, and not its instruction"
              : ended == PROOF_ENDED + 2 ? "it saw its instruction change, and not its numbers" : "it saw nothing change";
        if (wrote_at) log_line("change: the copy ended with code %u, %u ms after its instruction was written: %s", ended, took, saw);
        else log_line("change: the copy ended with code %u; its instruction was not written: %s", ended, saw);
        if (wrote_code && ((ended - PROOF_ENDED) & 2) && took > TARGET_SEEN_MS)
            log_line("change: that is later than %u ms: the copy came to its new instruction by itself, not by the call that tells the processor",
                     TARGET_SEEN_MS);
    }
    if (said) proof.data = 1; /* it said so itself, whatever its end was */
    os.CloseHandle(started);
    job_alive();
    /* What was changed in the copy went with the copy: it is not something to put back. */
    i = 0;
    while (i < changed_count) {
        if (changed[i].process_id == id) changed[i] = changed[--changed_count];
        else i++;
    }
    if (!record_write()) proof.data = proof.code = 0; /* without a record nothing is changed */
    log_line("change: proven for memory that can be written: %s; for memory that cannot (code): %s", proof.data ? "yes" : "NO", proof.code ? "yes" : "NO");
}

/* ---- looking for a run of numbers ---- */

/* Every place in what the program holds of its own, and may write, where the numbers stand one
 * after the other, each a word, at an address that is a multiple of four. *whole: the search went
 * from one end to the other with every question answered and every page read that was to be
 * read. *unread: pages that were not read. *unanswered: an address the system gave no answer
 * about, asked three times; the search ends there. The pages are read under rule 3 of copy.c,
 * one at a time, each asked about first.
 *
 * of_class: the line says which class its numbers are part of (rule 3, the last paragraph). Then how
 * far a run of pages reaches is asked before any page of it is read; a run longer than
 * CLASS_RUN_MOST is passed over and counted; and where the numbers stand, the place counts only if
 * class_stands says yes. What else such a search met is left in class_search. For any other line
 * nothing here is different from what it was. */
static int search_answer(uptr at, MEMORY_INFO *info)
{
    int answered = 0, tries;
    for (tries = 0; tries < 3 && !answered; tries++) {
        if (tries) os_sleep(2);
        memset(info, 0, sizeof *info);
        answered = os.VirtualQueryEx(opened.handle, (const void *)at, info, sizeof *info) >= sizeof *info && (uptr)info->base <= at &&
                   info->size >= PAGE && !(info->size & (PAGE - 1)) && (uptr)info->base + info->size > at;
    }
    return answered;
}

static i32 find_run(const u32 *run, i32 count, uptr *places, i32 cap, int *whole, u32 *unread, uptr *unanswered, int of_class)
{
    static u8 window[PAGE + CHANGE_WORDS * 4]; /* the end of the page before, then the page */
    uptr at = PROGRAMS_FROM, expected_next = 0;
    u32 asked = 0, read_bytes = 0;
    i32 found = 0, keep = 0, tail = (count - 1) * 4;
    *whole = 1;
    *unread = 0;
    *unanswered = 0;
    memset(&class_search, 0, sizeof class_search);
    while (at < LIBRARIES_FROM && !job_should_stop() && !given_up) {
        MEMORY_INFO info;
        uptr reach, page;
        int answered = 0, tries;
        if (++asked > 200000) {
            *whole = 0;
            break;
        }
        for (tries = 0; tries < 3 && !answered; tries++) {
            if (tries) os_sleep(2);
            memset(&info, 0, sizeof info);
            answered = os.VirtualQueryEx(opened.handle, (const void *)at, &info, sizeof info) >= sizeof info && (uptr)info.base <= at &&
                       info.size >= PAGE && !(info.size & (PAGE - 1)) && (uptr)info.base + info.size > at;
        }
        if ((asked & 255) == 0) job_alive();
        if (!answered) {
            /* What the system does not answer about may hold the numbers unseen: the search ends here. */
            *unanswered = at;
            *whole = 0;
            break;
        }
        reach = (uptr)info.base + info.size;
        if (reach > LIBRARIES_FROM || reach < at) reach = LIBRARIES_FROM;
        if (info.state == STATE_IN_USE && info.kind == KIND_OWN && writable(info.protection)) {
            if (of_class) {
                /* Rule 3, the last paragraph. A run is the pages of one stretch that follow on each other, in use
                 * and writable; the system may answer for it in several parts. How far it reaches is asked before
                 * any page of it is read. Where that cannot be asked, nothing of it is read and the search ends. */
                int open_end = 0;
                while (reach < LIBRARIES_FROM) {
                    MEMORY_INFO next;
                    uptr next_reach;
                    if (++asked > 200000) {
                        *whole = 0;
                        open_end = 1;
                        break;
                    }
                    if ((asked & 255) == 0) job_alive();
                    if (!search_answer(reach, &next)) {
                        *unanswered = reach;
                        *whole = 0;
                        open_end = 1;
                        break;
                    }
                    if (next.state != STATE_IN_USE || next.kind != KIND_OWN || !writable(next.protection) ||
                        (uptr)next.allocation_base != (uptr)info.allocation_base)
                        break; /* the run ends here */
                    next_reach = (uptr)next.base + next.size;
                    if (next_reach > LIBRARIES_FROM || next_reach < reach) next_reach = LIBRARIES_FROM;
                    reach = next_reach;
                }
                if (open_end) break;
                if (reach - at > CLASS_RUN_MOST) {
                    /* Not read: numbers that stand in it are not seen, and the log says how much that was. */
                    class_search.passed_pages += (u32)((reach - at) / PAGE);
                    class_search.passed_runs++;
                    at = reach;
                    continue;
                }
            }
            for (page = at; page < reach && !job_should_stop() && !given_up; page += PAGE) {
                i32 i, k;
                if (read_bytes >= CHANGE_SEARCH_MOST) {
                    *whole = 0;
                    forget_answers();
                    return found;
                }
                if (page != expected_next) keep = 0; /* not right behind the page before: nothing carries over */
                if (read_page(opened.handle, page, window + keep, 0) <= 0) {
                    /* The system called the stretch in use and writable, and this page of it is not
                     * to be read, or cannot be: the numbers may stand there unseen. */
                    ++*unread;
                    *whole = 0;
                    keep = 0;
                    expected_next = 0;
                    continue;
                }
                read_bytes += PAGE;
                /* The window begins with the last words of the page before, as many as a run
                 * that crosses the border can have there: a run that lay wholly in that page was
                 * seen when that page was read, and none is seen twice. */
                for (i = 0; i + count * 4 <= keep + (i32)PAGE; i += 4) {
                    for (k = 0; k < count; k++) {
                        u32 v = window[i + k * 4] | ((u32)window[i + k * 4 + 1] << 8) | ((u32)window[i + k * 4 + 2] << 16) | ((u32)window[i + k * 4 + 3] << 24);
                        if (v != run[k]) break;
                    }
                    if (k == count) {
                        uptr where = page - (uptr)keep + (uptr)i;
                        int stands = of_class ? class_stands(opened.handle, where) : 1;
                        if (stands < 0) {
                            /* It could not be asked or read what these numbers are part of: a place of the
                             * line may stand here untold, and the search is not whole. */
                            class_search.untold++;
                            *whole = 0;
                        } else if (!stands) {
                            class_search.elsewhere++; /* in something that is no object of the class: no place of the line */
                        } else {
                            if (found < cap) places[found] = where;
                            found++;
                        }
                    }
                }
                if (tail > 0) memmove(window, window + keep + PAGE - tail, (uptr)tail);
                keep = tail;
                expected_next = page + PAGE;
                if ((page & 0xFFFFF) == 0) job_alive();
            }
        }
        at = reach;
    }
    forget_answers();
    if (job_should_stop() || given_up) *whole = 0;
    return found;
}

/* ---- "know NAME": which stretches of a program show themselves to be its own (rule 4) ---- */

/* One stretch has been walked to its end. What it says now, and what it said before, decide what
 * is remembered of it (the table above). */
static void seen_settle(u32 process_id, uptr base, uptr end, u32 aside, int other, u32 *learned, u32 *hidden, u32 *others, int *full)
{
    i32 k = seen_find(process_id, base);
    u8 says = other ? SAID_OTHER : aside ? SAID_OWN : SAID_NOTHING;
    if (other) ++*others;
    else if (aside) ++*learned;
    else ++*hidden;
    if (k < 0) {
        if (seen_count >= SEEN_MOST) {
            *full = 1; /* not remembered: nothing is taken on trust of it */
            return;
        }
        k = seen_count++;
        seen[k].id = process_id;
        seen[k].base = base;
        seen[k].size = end - base;
        seen[k].said = says;
        seen[k].look = look_number;
        return;
    }
    seen[k].look = look_number;
    if (seen[k].said == SAID_OTHER) return; /* and it stays so */
    if (says == SAID_OTHER || seen[k].size != end - base) {
        /* It says it is something else now, or another stretch lies there than the one first seen. */
        seen[k].said = SAID_OTHER;
        seen[k].size = end - base;
        return;
    }
    if (says == SAID_OWN) seen[k].said = SAID_OWN; /* one that said nothing before shows itself now; one that is full now keeps what it showed */
}

static void change_know(const char *text)
{
    static wch name[80];
    char narrow[80];
    i32 n = 0, i, count, found = 0;
    while (*text && *text != ' ' && n < (i32)sizeof narrow - 1) narrow[n++] = *text++;
    narrow[n] = 0;
    wide_from_utf8(name, countof(name), narrow);
    if (!name[0] || *text) {
        writer_put(&list, "bad-line\t\t\t\tknow %s%s\r\n", narrow, text);
        job_item(0);
        return;
    }
    if (!os.VirtualQueryEx) {
        writer_put(&list, "no-system-function\t\t\t\tknow %w\r\n", name);
        job_item(0);
        return;
    }
    count = programs();
    if (!programs_listed(count, "know", name)) return;
    if (!reading_possible("know", name)) return;
    for (i = 0; i < count && !job_should_stop() && !given_up; i++) {
        const ProcessInfo *p = &processes[i];
        uptr at = PROGRAMS_FROM, base = 0, end = 0, stopped_at = 0, file_to = 0;
        u32 asked = 0, aside = 0, learned = 0, hidden = 0, others = 0;
        int other = 0, in_stretch = 0, whole = 1, full = 0, file = 0;
        i32 l;
        if (!p->process_id || !wstr_eq_nocase(base_name(p->exe), name) || !may_look_at(p)) continue;
        found = 1;
        if (program_kind(p) || p->process_id == facts.own_id || wstr_eq_nocase(base_name(p->exe), base_name(path_self))) {
            writer_put(&list, "left-alone\t\t\t\tknow %w in %08x: this program is never looked through\r\n", name, p->process_id);
            job_item(0);
            continue;
        }
        if (!program_ready(p, "know", name, 1)) continue;
        look_number++;
        while (at < LIBRARIES_FROM) {
            MEMORY_INFO info;
            uptr next;
            int answered = 0, tries;
            if (++asked > 200000 || job_should_stop() || given_up) {
                whole = 0;
                stopped_at = at;
                break;
            }
            for (tries = 0; tries < 3 && !answered; tries++) {
                if (tries) os_sleep(2);
                memset(&info, 0, sizeof info);
                answered = os.VirtualQueryEx(opened.handle, (const void *)at, &info, sizeof info) >= sizeof info && (uptr)info.base <= at &&
                           info.size >= PAGE && !(info.size & (PAGE - 1)) && (uptr)info.base + info.size > at;
            }
            if ((asked & 255) == 0) job_alive();
            if (!answered) {
                /* What the system does not answer about may be the page that says what a stretch is:
                 * the stretch in hand is not remembered, and the look ends here. */
                whole = 0;
                stopped_at = at;
                break;
            }
            next = (uptr)info.base + info.size;
            /* A stretch ends where free addresses begin and where another stretch begins. */
            if (in_stretch && (info.state == STATE_FREE || (uptr)info.allocation_base != base)) {
                seen_settle(p->process_id, base, end, aside, other, &learned, &hidden, &others, &full);
                if (file && end > file_to) file_to = end;
                in_stretch = 0;
            }
            if (info.state != STATE_FREE) {
                if (!in_stretch) {
                    in_stretch = 1;
                    base = (uptr)info.allocation_base;
                    end = (uptr)info.base;
                    aside = 0;
                    file = 0;
                    /* It has to begin where the system says it was set aside, on a page boundary, in the programs' part. */
                    other = !base || (base & (PAGE - 1)) || base < PROGRAMS_FROM || (uptr)info.base != base;
                }
                if ((uptr)info.base != end) other = 1; /* its parts do not follow on each other */
                if (info.state == STATE_IN_USE && info.kind == KIND_OWN) {
                    /* a page in use: says nothing either way on the unit */
                } else if (info.state == STATE_SET_ASIDE && info.kind == KIND_OWN) {
                    aside++;
                } else {
                    other = 1; /* a view of a file, a part of a program file, or a kind this program does not know */
                    if (info.state == STATE_SET_ASIDE && info.kind == KIND_OF_A_PROGRAM_FILE) file = 1;
                }
                end = next;
            }
            at = next;
        }
        /* The last stretch: remembered only if the look came to the end of the programs' part with it. */
        if (in_stretch && whole) {
            seen_settle(p->process_id, base, end, aside, other, &learned, &hidden, &others, &full);
            if (file && end > file_to) file_to = end;
        }
        /* What this look learned of the program as a whole takes the place of what an earlier look learned. */
        l = looked_find(p->process_id);
        if (l < 0 && looked_count < LOOKED_MOST) l = looked_count++;
        if (l >= 0) {
            looked[l].id = p->process_id;
            looked[l].file_to = file_to;
            looked[l].whole = whole;
        }
        forget_answers();
        {
            i32 k;
            u32 kept = 0, gone = 0;
            for (k = 0; k < seen_count; k++) {
                if (seen[k].id != p->process_id) continue;
                /* A look that came to its end and did not find a stretch again: whatever lies there later is another one. */
                if (whole && seen[k].look != look_number && seen[k].said != SAID_OTHER) {
                    seen[k].said = SAID_OTHER;
                    gone++;
                }
                if (seen[k].said == SAID_OWN) kept++;
            }
            if (gone) log_line("change: %u stretches that an earlier look saw are not there any more: nothing at their addresses is taken on trust", gone);
            log_line("change: %w (%08x) looked through, %u answers: %u stretches show themselves to be its own now; %u are in use to their last "
                     "page and say nothing; %u are something else; %u are remembered as its own in all%s", name, p->process_id, asked, learned, hidden,
                     others, kept, full ? "; THERE WAS NOT ROOM TO REMEMBER THEM ALL" : "");
            if (!whole) log_line("change: the look through %w ended at %P: what lies from there on is not known", name, stopped_at);
            else log_line("change: the program's own file reaches to %P in memory: as far as the last stretch that says it is part of a program file", file_to);
            writer_put(&list, "%s\t\t\t\tknow %w in %08x: %u stretches show themselves to be its own, %u say nothing, %u are something else; %u "
                       "remembered in all\r\n", !whole ? "not-whole" : full ? "no-room-for-all" : "known", name, p->process_id, learned, hidden, others,
                       kept);
        }
        if (!whole || full) job_item(0);
    }
    if (!found) not_found("not-running", "know", name);
}

/* ---- "needs NAME": the lines after it change something only if words stand changed in that program ----
 *
 * A plan may make one change before a phone session and another during it that has sense only if
 * the first was made (in T-0015: the renderer is told a height of 848 only where the session was
 * set up for 848). "needs NAME" stands between the two: if no word is on record as changed, and
 * not put back, in a program of that name that still runs, no line after it in the same plan
 * changes memory or moves a plane. It reads the record and the list of programs and nothing else.
 * "restore" is carried out whatever a "needs" line found. */
static int changes_barred; /* a "needs" line of the plan in hand did not hold */

static void change_needs(const char *text)
{
    static wch name[80];
    char narrow[80];
    i32 n = 0, i, standing = 0;
    while (*text && *text != ' ' && n < (i32)sizeof narrow - 1) narrow[n++] = *text++;
    narrow[n] = 0;
    wide_from_utf8(name, countof(name), narrow);
    if (!name[0] || *text || !name_fits(name)) {
        /* Half a line: what it was to ask for cannot be said to be there. */
        changes_barred = 1;
        writer_put(&list, "bad-line\t\t\t\tneeds %s%s\r\n", narrow, text);
        job_item(0);
        return;
    }
    record_load();
    if (record_state == 1) {
        programs();
        record_prune();
        for (i = 0; i < changed_count; i++)
            if (wstr_eq_nocase(changed[i].name, name) && changed[i].after != changed[i].before) standing++;
    }
    if (standing) {
        log_line("change: %d words stand on record as changed in %w: the lines after this one are carried out", standing, name);
        writer_put(&list, "there\t\t\t\tneeds %w: %u words stand changed\r\n", name, (u32)standing);
        return;
    }
    changes_barred = 1;
    log_line("change: no word stands on record as changed in a running %w: no line after this one in this plan changes memory or moves a plane", name);
    writer_put(&list, "not-there\t\t\t\tneeds %w: nothing stands changed in it; what follows changes nothing\r\n", name);
}

/* Said by a line that would change something, after a "needs" line that did not hold. 1 when the line is to be left out. */
static int change_barred(const char *verb, const char *line)
{
    if (!changes_barred) return 0;
    log_line("change: left out, because what this plan needs was not there: %s %s", verb, line);
    writer_put(&list, "left-out\t\t\t\t%s %s\r\n", verb, line);
    return 1;
}

/* ---- the lines of a plan ---- */

/* A number as a plan writes it: decimal, or hexadecimal behind 0x. 0 when there is none. */
static int number_of(const char **p, u32 *out)
{
    const char *s = *p;
    u32 v = 0;
    i32 digits = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        for (s += 2; digits < 8; s++, digits++) {
            if (*s >= '0' && *s <= '9') v = v * 16 + (u32)(*s - '0');
            else if (*s >= 'a' && *s <= 'f') v = v * 16 + (u32)(*s - 'a' + 10);
            else if (*s >= 'A' && *s <= 'F') v = v * 16 + (u32)(*s - 'A' + 10);
            else break;
        }
    } else {
        for (; *s >= '0' && *s <= '9' && digits < 10; s++, digits++) {
            if (v > 429496729u || (v == 429496729u && *s > '5')) return 0; /* more than a word holds */
            v = v * 10 + (u32)(*s - '0');
        }
    }
    if (!digits || (*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z')) return 0;
    *out = v;
    *p = s;
    return 1;
}

/* Numbers with commas between them. The count, or 0 when the list is not a list. */
static i32 numbers_of(const char **p, u32 *out, i32 cap)
{
    i32 n = 0;
    for (;;) {
        if (n >= cap || !number_of(p, &out[n])) return 0;
        n++;
        if (**p != ',') break;
        ++*p;
    }
    return n;
}

static int word_after(const char **p, const char *word)
{
    const char *s = *p;
    i32 i;
    while (*s == ' ') s++;
    for (i = 0; word[i]; i++)
        if (s[i] != word[i]) return 0;
    if (s[i] != ' ') return 0;
    s += i;
    while (*s == ' ') s++;
    *p = s;
    return 1;
}

/* An address as a plan writes it: one to eight hexadecimal digits, and a blank after it. */
static int address_of(const char **p, u32 *out)
{
    const char *s = *p;
    u32 v = 0;
    i32 digits = 0;
    for (; digits < 8; s++, digits++) {
        if (*s >= '0' && *s <= '9') v = v * 16 + (u32)(*s - '0');
        else if (*s >= 'a' && *s <= 'f') v = v * 16 + (u32)(*s - 'a' + 10);
        else if (*s >= 'A' && *s <= 'F') v = v * 16 + (u32)(*s - 'A' + 10);
        else break;
    }
    if (!digits || *s != ' ') return 0;
    *out = v;
    *p = s;
    return 1;
}

/* A number in hexadecimal as a plan writes it behind "class": one to eight digits. What follows it is the caller's to judge. */
static int hex_of(const char **p, u32 *out)
{
    const char *s = *p;
    u32 v = 0;
    i32 digits = 0;
    for (; digits < 8; s++, digits++) {
        if (*s >= '0' && *s <= '9') v = v * 16 + (u32)(*s - '0');
        else if (*s >= 'a' && *s <= 'f') v = v * 16 + (u32)(*s - 'a' + 10);
        else if (*s >= 'A' && *s <= 'F') v = v * 16 + (u32)(*s - 'A' + 10);
        else break;
    }
    if (!digits) return 0;
    *out = v;
    *p = s;
    return 1;
}

static void change_refused(const char *why, const char *line)
{
    writer_put(&list, "%s\t\t\t\tchange %s\r\n", why, line);
    job_item(0);
}

/* The named program, if it is one a change may be made in (rule 4), opened for asking and
 * reading (with copy.c's proof for that) and for writing. NULL when not. */
static const ProcessInfo *change_program(const wch *name, const char *line)
{
    i32 i, n = programs();
    if (!programs_listed(n, "change", name)) return NULL;
    if (!reading_possible("change", name)) return NULL;
    for (i = 0; i < n; i++) {
        const ProcessInfo *p = &processes[i];
        if (!p->process_id || !wstr_eq_nocase(base_name(p->exe), name)) continue;
        if (program_kind(p) || p->process_id == facts.own_id || wstr_eq_nocase(base_name(p->exe), base_name(path_self))) {
            log_line("change: %w is a program nothing is ever changed in", name);
            change_refused("left-alone", line);
            return NULL;
        }
        if (!program_ready(p, "change", name, 1)) return NULL;
        if (!writing_open(p->process_id, base_name(p->exe))) {
            change_refused("not-opened", line);
            return NULL;
        }
        return p;
    }
    not_found("not-running", "change", name);
    return NULL;
}

static void change_line_made(const char *text)
{
    static wch name[80];
    static uptr places[CHANGE_PLACES], stretches[CHANGE_PLACES];
    /* Every word the line is to change, in the order they are written. */
    static uptr todo_at[CHANGE_LINE_MOST], todo_stretch[CHANGE_LINE_MOST], todo_run[CHANGE_LINE_MOST];
    static u32 todo_expect[CHANGE_LINE_MOST], todo_put[CHANGE_LINE_MOST], todo_holds[CHANGE_LINE_MOST], todo_error[CHANGE_LINE_MOST];
    static u32 todo_shape[CHANGE_LINE_MOST], todo_sum[CHANGE_LINE_MOST];
    u32 run_shape, run_sum = 0;
    static int todo_result[CHANGE_LINE_MOST];
    char narrow[80];
    const char *p = text, *line = text;
    const ProcessInfo *program;
    const wch *exe;
    uptr unanswered = 0;
    u32 expect[CHANGE_WORDS], put[CHANGE_WORDS], least = 0, most = 0, address = 0, unread = 0, holds = 0;
    i32 n = 0, count = 0, puts = 0, found = 0, todo = 0, written = 0, changing = 0, i, k, w, first;
    int by_search, whole = 1, ok = 1, on_record, object_bad = 0;
    memset(&object, 0, sizeof object);
    while (*p && *p != ' ' && n < (i32)sizeof narrow - 1) narrow[n++] = *p++;
    narrow[n] = 0;
    wide_from_utf8(name, countof(name), narrow);
    by_search = word_after(&p, "find");
    if (by_search) {
        count = numbers_of(&p, expect, CHANGE_WORDS);
        if (!count || !word_after(&p, "places") || !number_of(&p, &least) || *p != '-') count = 0;
        if (count) {
            p++;
            if (!number_of(&p, &most)) count = 0;
        }
    } else if (word_after(&p, "at")) {
        if (address_of(&p, &address) && word_after(&p, "expect")) count = numbers_of(&p, expect, CHANGE_WORDS);
        least = most = 1;
    }
    if (count && word_after(&p, "put")) puts = numbers_of(&p, put, CHANGE_WORDS);
    while (puts && !object_bad && word_after(&p, "object")) {
        /* What the numbers are part of: a library's name, and where the address of a table of functions of that
         * library stands, counted from the first number, in hexadecimal: so many bytes ahead of it, or behind it
         * with a minus sign; a multiple of four, no further than one page, and behind only beyond the last of the
         * line's numbers. At most two such things in a line. */
        char library[CHANGE_NAME];
        i32 m = 0, which = object.given;
        u32 distance = 0;
        int behind = 0;
        if (which >= OBJECT_CLAIMS) {
            object_bad = 1;
            break;
        }
        while (*p == ' ') p++;
        while (*p && *p != ' ' && m < (i32)sizeof library - 1) library[m++] = *p++;
        library[m] = 0;
        wide_from_utf8(object.library[which], countof(object.library[which]), library);
        while (*p == ' ') p++;
        if (*p == '-') {
            behind = 1;
            p++;
        }
        for (m = 0; m < 8; p++, m++) {
            if (*p >= '0' && *p <= '9') distance = distance * 16 + (u32)(*p - '0');
            else if (*p >= 'a' && *p <= 'f') distance = distance * 16 + (u32)(*p - 'a' + 10);
            else if (*p >= 'A' && *p <= 'F') distance = distance * 16 + (u32)(*p - 'A' + 10);
            else break;
        }
        if (!(by_search && m > 0 && library[0] && name_fits(object.library[which]) && distance >= 4 && distance <= PAGE && !(distance & 3) &&
              (!behind || distance >= (u32)count * 4) && (!*p || *p == ' '))) {
            object_bad = 1; /* and half a line is never acted on */
            break;
        }
        object.distance[which] = distance;
        object.behind[which] = behind;
        object.given = which + 1;
    }
    if (puts && !object_bad && word_after(&p, "class")) {
        /* From version 0.7.1: which class the numbers are part of, said exactly (rule 3, the last paragraph). A
         * library's name; how far into that library the class's table of functions lies, in hexadecimal, a multiple
         * of four and not nought; and how many bytes ahead of the first number the address of that table stands, in
         * hexadecimal, a multiple of four from 4 to one page. Only in a line that looks for its numbers, never
         * together with "object", and the line ends with it. */
        char library[CHANGE_NAME];
        i32 m = 0;
        u32 offset = 0, distance = 0;
        int good = by_search && !object.given;
        while (*p && *p != ' ' && m < (i32)sizeof library - 1) library[m++] = *p++;
        library[m] = 0;
        good = good && m > 0 && *p == ' ';
        if (good) {
            wide_from_utf8(object.library[0], countof(object.library[0]), library);
            good = name_fits(object.library[0]);
        }
        while (*p == ' ') p++;
        good = good && hex_of(&p, &offset) && *p == ' ';
        while (*p == ' ') p++;
        good = good && hex_of(&p, &distance) && !*p;
        if (good && offset && !(offset & 3) && distance >= 4 && distance <= PAGE && !(distance & 3)) {
            object.given = 1;
            object.behind[0] = 0;
            object.distance[0] = distance;
            object.exact = 1;
            object.offset = offset;
        } else {
            object_bad = 1; /* and half a line is never acted on */
        }
    }
    if (object_bad) object.given = object.exact = 0;
    object.count = count;
    for (i = 0; i < count && i < puts; i++)
        if (expect[i] != put[i]) changing++;
    if (*p || object_bad || !name_fits(name) || !count || puts != count || !changing || (by_search && count < 2) || least < 1 || most < least ||
        most > CHANGE_PLACES || (!by_search && (address & 3))) {
        object.given = 0;
        /* Half a line is never acted on; nor is one whose program has a name the record cannot hold. */
        change_refused("bad-line", line);
        return;
    }
    if (change_barred("change", line)) {
        object.given = 0;
        return;
    }
    /* Rule 1. */
    if (!change_word_on_stick) {
        log_line("change: the stick does not hold RIDGE\\write.txt: nothing is changed");
        change_refused("not-allowed", line);
        return;
    }
    if (!os.VirtualQueryEx || !os.WriteProcessMemory || !os.ReadProcessMemory) {
        change_refused("no-system-function", line);
        return;
    }
    /* Rule 7: what earlier starts left, before this one writes anything. */
    record_load();
    if (record_state != 1) {
        change_refused("record-not-readable", line);
        return;
    }
    record_prune();
    /* Rule 6, before a program of the car is even opened for writing. */
    prove_once();
    if (!proof.data) {
        log_line("change: the proof for memory that can be written did not hold: nothing is changed by this line");
        change_refused("no-proof", line);
        return;
    }
    program = change_program(name, line);
    if (!program) {
        object.given = 0;
        return;
    }
    exe = base_name(program->exe);
    stretch_asked.id = 0;
    if (object.exact) {
        /* Rule 3, the last paragraph: where the class's table of functions lies in this program, by the system's
         * own list of its libraries. Without that there is nothing to know a place by: nothing is read, and
         * nothing is written. */
        Search library;
        const char *why = NULL;
        library.wanted = object.library[0];
        library.base = 0;
        library.size = 0;
        module_list(program->process_id, match_module, &library);
        if (!library.base || !library.size) why = "that library is not among the libraries the system lists for the program";
        else if (library.base < LIBRARIES_FROM || !library_place_ok(library.base, library.size))
            why = "what the system lists under that name does not lie where libraries lie";
        else if (object.offset >= library.size) why = "the library is not as large as the line says its table of functions lies into it";
        if (why) {
            log_line("change: the line names a class of %w, and %s: nothing is read and nothing is written", object.library[0], why);
            change_refused("class-not-found", line);
            writing_close();
            return;
        }
        object.table = (u32)library.base + object.offset;
        log_line("change: the line's class is the one whose table of functions lies %x bytes into %w, which %w has loaded at %P (%x bytes): a place "
                 "counts only where %08x stands %x bytes ahead of its first number", object.offset, object.library[0], name, library.base, library.size,
                 object.table, object.distance[0]);
    }
    if (by_search) {
        found = find_run(expect, count, places, CHANGE_PLACES, &whole, &unread, &unanswered, object.exact);
        log_line("change: the %d numbers stand at %d places in what %w holds of its own%s", count, found, name, whole ? "" : "; THE SEARCH WAS NOT MADE WHOLE");
        if (object.exact) {
            /* What the count above is a count of, for a line that names a class. */
            log_line("change: those are the places where the numbers are part of an object of the line's class; at %u more places they stand in "
                     "something else, which is no place of the line and is left alone", class_search.elsewhere);
            if (class_search.untold)
                log_line("change: at %u places it could not be asked or read what the numbers are part of", class_search.untold);
            log_line("change: %u pages in %u runs of more than %u kB were passed over and not looked through: the count of places is the count of what "
                     "was looked through", class_search.passed_pages, class_search.passed_runs, CLASS_RUN_MOST >> 10);
        }
        if (unread) log_line("change: %u pages of what it holds of its own could not be read", unread);
        if (unanswered) log_line("change: the system gave no answer about its addresses from %P on", unanswered);
        if (!whole) {
            change_refused("search-not-whole", line);
            writing_close();
            return;
        }
        if (!found) {
            /* None of what the line expects. If what it is to put stands there already, at as many places as
             * the line allows, there is nothing to do, and nothing has failed: a line may stand in a plan twice,
             * so that a second try is made where the first came too early. */
            int put_whole = 1;
            u32 put_unread = 0;
            uptr put_unanswered = 0;
            i32 there = find_run(put, count, places, CHANGE_PLACES, &put_whole, &put_unread, &put_unanswered, object.exact);
            if (put_whole && there >= (i32)least && there <= (i32)most) {
                log_line("change: the numbers the line is to put stand at %d places already, and the ones it expects at none: nothing is written", there);
                writer_put(&list, "as-wanted-already\t\t\t\tchange %s\r\n", line);
                writing_close();
                object.given = 0;
                return;
            }
        }
        if (found < (i32)least || found > (i32)most) {
            log_line("change: the line allows %u to %u places: nothing is written", least, most);
            change_refused("found-at-another-number-of-places", line);
            writing_close();
            return;
        }
        for (i = 1; i < found; i++) {
            if (places[i] - places[i - 1] >= (uptr)count * 4) continue;
            log_line("change: the places at %P and %P lie over each other: nothing is written", places[i - 1], places[i]);
            change_refused("places-overlap", line);
            writing_close();
            return;
        }
    } else {
        places[0] = (uptr)address;
        found = 1;
    }
    /* Rules 3 and 4, before anything is written: every word of every place, the ones that stay as
     * they are too, by the system's own answers and by what it holds. */
    for (i = 0; i < found && ok; i++) {
        object.place = places[i];
        if (object.exact) {
            /* Rule 3, the last paragraph: the word that says which class the numbers are part of, once more, through
             * the handle that writes, before anything of the line goes on record. */
            int stands = class_stands(writing.handle, places[i]);
            if (stands != 1) {
                log_line("change: at %P %s: nothing is written", places[i],
                         stands ? "it can no longer be asked or read what the numbers are part of"
                                : "the numbers are no longer part of an object of the line's class");
                ok = 0;
            }
        }
        for (k = 0; k < count && ok; k++) {
            uptr stretch = 0;
            ok = word_as_expected(writing.handle, program->process_id, places[i] + (uptr)k * 4, expect[k], &stretch);
            if (ok && k && stretch != stretches[i]) {
                log_line("change: the words at %P do not lie in one stretch of memory: nothing is written", places[i]);
                ok = 0;
            }
            if (ok && !k) stretches[i] = stretch;
        }
    }
    object.given = 0; /* what the line said of its numbers has been used, or not: nothing after this goes by it */
    if (!ok) {
        change_refused("not-carried-out", line);
        writing_close();
        return;
    }
    /* Rule 7, for the way back: with each word, the run it was found in. How many numbers the run has, which of them
     * this line changes, and a checksum of the ones it leaves as they are: those are what the word is known again by. */
    run_shape = (u32)count;
    for (k = 0; k < count; k++) {
        if (expect[k] != put[k]) run_shape |= 1u << (8 + k);
        else run_sum = crc32_update(run_sum, (const u8 *)&expect[k], sizeof expect[k]);
    }
    for (i = 0; i < found; i++)
        for (k = 0; k < count; k++) {
            if (expect[k] == put[k]) continue;
            todo_at[todo] = places[i] + (uptr)k * 4;
            todo_stretch[todo] = stretches[i];
            todo_run[todo] = places[i];
            todo_shape[todo] = run_shape;
            todo_sum[todo] = run_sum;
            todo_expect[todo] = expect[k];
            todo_put[todo] = put[k];
            todo_holds[todo] = expect[k];
            todo_error[todo] = 0;
            todo_result[todo] = W_PAGE;
            todo++;
        }
    /* Rule 7: no two lines may be known by each other's numbers. Number by number of each place: a line may change a
     * word that is on record itself (the same line a second time, or a line that changes the same word again: what
     * is on record for the word is brought up with it). It may not change a number that a word on record is known by
     * and that is not itself a changed word of that run: the way back of that word would find its run gone, and leave
     * this program's number in it. And it may not take a word on record into its own run as a number it leaves as it
     * is: its own words would then be known by a number that the way back takes away. Such a line is not carried out. */
    for (i = 0; i < found; i++) {
        i32 j;
        for (j = 0; j < count; j++) {
            uptr a = places[i] + (uptr)j * 4;
            int changes = expect[j] != put[j];
            for (k = 0; k < changed_count; k++) {
                const Changed *e = &changed[k];
                u32 n = e->run_shape & 0xFFu;
                int over = 0;
                if (e->process_id != program->process_id) continue;
                if (e->address == a) over = !changes;
                else if (changes && e->run && a >= e->run && a < e->run + (uptr)n * 4 && !((e->run_shape >> (8 + (u32)((a - e->run) / 4))) & 1u)) over = 1;
                if (!over) continue;
                log_line("change: the number at %P %s a word on record at %P: a line may not change what another line's way back goes by, nor be "
                         "known by a word that goes back; nothing is written", a,
                         changes ? "would be changed, and is one of the numbers beside" : "would be left as it is in this line's run, and is itself",
                         e->address);
                change_refused("over-another-line", line);
                writing_close();
                return;
            }
        }
    }
    /* Rule 7: all of them on record, in one write of the record, before the first is written. */
    on_record = record_intents(program->process_id, exe, todo_at, todo_stretch, todo_expect, todo_put, todo, CHANGE_KEPT - CHANGE_KEPT_FOR_THE_PROOF,
                               todo_run, todo_shape, todo_sum);
    if (on_record != 1) {
        if (on_record) log_line("change: the words could not be put on record in the data folder: nothing is written");
        else log_line("change: the record has no room for the %d words of this line: nothing is written", todo);
        change_refused(on_record ? "no-record" : "record-full", line);
        writing_close();
        return;
    }
    /* Rule 3, place by place: every word of the place once more, then its writes one after the
     * other. No file is touched and no line is written until the place is done. */
    for (i = 0, w = 0; i < found && ok; i++) {
        int of_the_class = 1;
        first = w;
        for (k = 0; k < count && ok; k++) ok = word_still(writing.handle, places[i] + (uptr)k * 4, stretches[i], expect[k], &holds) == W_DONE;
        /* For a line that names a class, the word that says so belongs to the same last look (rule 3, the last
         * paragraph): the thing the numbers were part of may have been handed back and its memory given to another
         * thing that holds the same numbers. Asked and read, and nothing else: no line, no file. */
        if (ok && object.exact) of_the_class = ok = class_stands(writing.handle, places[i]) == 1;
        for (k = 0; k < count && ok; k++) {
            if (expect[k] == put[k]) continue;
            todo_result[w] = data_word_write(writing.handle, todo_at[w], todo_stretch[w], todo_expect[w], todo_put[w], &todo_holds[w], &todo_error[w]);
            ok = todo_result[w] == W_DONE;
            w++;
        }
        if (!of_the_class)
            log_line("change: at %P the numbers are no longer part of an object of the line's class, or that can no longer be asked or read: "
                     "nothing more is written", places[i]);
        else if (w == first) log_line("change: at %P the numbers are no longer what was looked at a moment ago: nothing more is written", places[i]);
        for (k = first; k < w; k++) {
            word_said(exe, program->process_id, todo_at[k], todo_expect[k], todo_put[k], todo_result[k], todo_holds[k], todo_error[k]);
            if (todo_result[k] == W_DONE) written++;
        }
    }
    if (!ok) {
        /* The line cannot be carried out whole: what it has written is put back, the last first. */
        for (k = w - 1; k >= 0; k--) {
            u32 back_holds = 0, back_error = 0;
            int result;
            if (todo_result[k] != W_DONE) continue;
            result = data_word_write(writing.handle, todo_at[k], todo_stretch[k], todo_put[k], todo_expect[k], &back_holds, &back_error);
            word_said(exe, program->process_id, todo_at[k], todo_put[k], todo_expect[k], result, back_holds, back_error);
            if (result == W_DONE || result == W_OTHER || result == W_DIFFERS)
                todo_holds[k] = back_holds;
            else
                log_line("change: THE WORD AT %P COULD NOT BE PUT BACK: it holds %08x where %08x stood; it stays on record", todo_at[k], todo_put[k],
                         todo_expect[k]);
        }
    }
    /* The record, brought to what the words hold now: in memory, and then in one write. A word
     * that was not come to holds what it held; one that cannot be read back stays on record as it is. */
    for (k = 0; k < todo; k++)
        if (k >= w || todo_result[k] != W_LOST) record_settle(program->process_id, todo_at[k], todo_holds[k]);
    if (!record_write()) log_line("change: the record on storage still names every word of this line; \"restore\" goes by what each word holds");
    writing_close();
    if (!ok) {
        change_refused("not-carried-out", line);
        return;
    }
    log_line("change: %d words changed at %d places in %w (%08x)", written, found, name, program->process_id);
    writer_put(&list, "changed\t%u\t\t\tchange %s\r\n", (u32)written, line);
}

/* One line "change ...". Whatever became of it, nothing of what it said of its numbers is left behind for anything
 * that comes after it: not the things it said they are part of, and not its class. (Nothing reads those between two
 * lines today, and the next line clears them before it reads itself: this is so that it stays true.) */
static void change_line(const char *text)
{
    change_line_made(text);
    memset(&object, 0, sizeof object);
}

/* Rule 7, on the way back: do the numbers of the word's run that the line left as they were still stand there?
 * A thing a program makes for a while (the phone program and the video chain make such things for a phone
 * session) can be handed back and its memory given out again; a word of the new thing that happens to hold the
 * number this program wrote is then not this program's word. The numbers that stood beside it tell: 1 they all
 * stand, 0 one of them is another number now, -1 one of them could not be read. */
static int run_stands(HANDLE process, const Changed *c, uptr stretch)
{
    u32 count = c->run_shape & 0xFFu, marks = c->run_shape >> 8, sum = 0, k, value = 0;
    uptr asked = 0;
    MEMORY_INFO info;
    if (!c->run) return 1; /* nothing of a run is on record for it: an earlier version's word, or the proof's */
    for (k = 0; k < count; k++) {
        uptr at = c->run + (uptr)k * 4, page = at & ~(uptr)(PAGE - 1);
        if ((marks >> k) & 1u) continue;
        if (page != asked || !asked) {
            /* A run may reach into the page beside the word's own. No number of it is read from a page that has not
             * been asked about: in use, plain, one the program can write, its own, and of the stretch the word lies in.
             * A page of the run that is anything else says that the thing is gone. */
            if (!word_page(process, at, &info)) return -1;
            if (info.state != STATE_IN_USE || !plain(info.protection) || !writable(info.protection) || info.kind != KIND_OWN ||
                (uptr)info.allocation_base != stretch)
                return 0;
            asked = page;
        }
        if (!word_get(process, at, &value)) return -1;
        sum = crc32_update(sum, (const u8 *)&value, sizeof value);
    }
    return sum == c->run_sum;
}

/* How many words on record were changed behind a line "needs plane N" that held, in this life of the program. */
static i32 change_with_the_plane(void)
{
    i32 i, meant = 0;
    if (record_state != 1) return 0;
    for (i = 0; i < changed_count; i++)
        if (changed[i].with_the_plane) meant++;
    return meant;
}

/* "restore": every word on record is put back if it still holds what was written (rule 7), and if the
 * numbers it was found among still stand beside it. with_the_plane_only: only the words that were changed
 * behind a line "needs plane N", when that plane is found no longer to stand where this program put it
 * (planes.inc): they had their sense from the moved plane, and go back when it does, without waiting for
 * the line "restore". */
static int restore_again; /* the way back met something a second look may get past (copy.c, copy_restore) */

static void change_restore(int with_the_plane_only)
{
    i32 i, n, back = 0, left = 0, meant = 0;
    const char *row = with_the_plane_only ? "restore: what was changed for the moved plane" : "restore";
    object.given = 0; /* the way back goes by the record, never by what a line said of its numbers */
    change_look_at_the_stick();
    record_load();
    if (with_the_plane_only) {
        /* Nothing is said where nothing of the kind is on record. */
        meant = change_with_the_plane();
        if (!meant) return;
        log_line("change: the plane no longer stands where this program put it: the %d words that were changed for it are put back now", meant);
    }
    if (record_state != 1) {
        writer_put(&list, "record-not-readable\t\t\t\trestore\r\n");
        job_item(0);
        return;
    }
    if (changed_count && !change_word_on_stick) {
        log_line("change: the stick does not hold RIDGE\\write.txt: nothing is put back");
        writer_put(&list, "not-allowed\t\t\t\t%s\r\n", row);
        job_item(0);
        return;
    }
    n = programs();
    record_prune();
    if (!changed_count) {
        if (with_the_plane_only) return;
        log_line("change: nothing is on record as changed: nothing to put back");
        writer_put(&list, "nothing-to-restore\t\t\t\trestore\r\n");
        return;
    }
    if (!os.VirtualQueryEx || !os.WriteProcessMemory || !os.ReadProcessMemory) {
        writer_put(&list, "no-system-function\t\t\t\t%s\r\n", row);
        job_item(0);
        return;
    }
    prove_once();
    if (!proof.data) {
        log_line("change: the proof for memory that can be written did not hold: nothing is put back, and the record stays");
        writer_put(&list, "no-proof\t\t\t\t%s\r\n", row);
        job_item(0);
        return;
    }
    if (!programs_listed(n, "restore", L"") || !reading_possible("restore", L"")) {
        log_line("change: programs cannot be looked at in this run: nothing is put back, and the record stays");
        restore_again = 1;
        return;
    }
    stretch_asked.id = 0;
    for (i = changed_count - 1; i >= 0; i--) {
        Changed c = changed[i];
        const ProcessInfo *p = NULL;
        MEMORY_INFO info;
        uptr stretch;
        u32 seen = 0, holds = 0, error = 0;
        int result, stands;
        i32 k;
        if (with_the_plane_only && !c.with_the_plane) continue;
        for (k = 0; k < n; k++)
            if (processes[k].process_id == c.process_id && wstr_eq_nocase(base_name(processes[k].exe), c.name)) p = &processes[k];
        if (!p) {
            /* Not among the programs listed, and the list was full: nothing is known of it. */
            log_line("change: %w (%08x) is not among the programs listed: its word at %P stays on record", c.name, c.process_id, c.address);
            left++;
            continue;
        }
        if (program_kind(p) || p->process_id == facts.own_id || wstr_eq_nocase(base_name(p->exe), base_name(path_self))) {
            log_line("change: %w is a program nothing is ever changed in: its entry is taken off the record", c.name);
            changed[i] = changed[--changed_count];
            continue;
        }
        if (!program_ready(p, "restore", c.name, 1) || !writing_open(p->process_id, c.name)) {
            left++;
            restore_again = 1;
            continue;
        }
        if (c.address >= PROGRAMS_FROM && c.address < LIBRARIES_FROM && word_page(writing.handle, c.address, &info) && info.state != STATE_IN_USE) {
            /* Free, or only set aside: the program gave the page back, and what stood in it went with it. */
            log_line("change: the page of the word at %P in %w is no longer in use: the word went with its page, is left alone and is off the record",
                     c.address, c.name);
            changed[i] = changed[--changed_count];
            continue;
        }
        /* The word as it is now: its page still in use and one the program can write, and what it holds. */
        if (c.address < PROGRAMS_FROM || c.address >= LIBRARIES_FROM || !word_page(writing.handle, c.address, &info) || info.state != STATE_IN_USE ||
            !plain(info.protection) || !writable(info.protection) || info.kind != KIND_OWN || !word_get(writing.handle, c.address, &seen)) {
            log_line("change: the word at %P in %w is no longer in memory the program can write, or cannot be read: it is left as it is and stays on record",
                     c.address, c.name);
            left++;
            continue;
        }
        stretch = (uptr)info.allocation_base;
        if (c.stretch && stretch != c.stretch) {
            /* Another stretch lies there now than the one the word was changed in. */
            log_line("change: the word at %P in %w lay in a stretch set aside at %P when it was changed, and the system names %P now: it went with "
                     "its stretch, is left alone and is off the record", c.address, c.name, c.stretch, stretch);
            changed[i] = changed[--changed_count];
            continue;
        }
        if (seen == c.before) {
            log_line("change: the word at %P in %w holds %08x already", c.address, c.name, c.before);
            changed[i] = changed[--changed_count];
            continue;
        }
        if (seen != c.after && seen != c.also) {
            log_line("change: the word at %P in %w holds %08x, neither what was written nor what stood there: it is left alone", c.address, c.name, seen);
            changed[i] = changed[--changed_count];
            continue;
        }
        if (!stretch_is_private(writing.handle, c.process_id, stretch, c.address, c.stretch != 0)) {
            left++;
            continue;
        }
        stands = run_stands(writing.handle, &c, stretch);
        if (stands < 0) {
            /* The system did not answer about a page of the run, or a read of it failed: a second look may get past that. */
            log_line("change: the numbers beside the word at %P in %w cannot be read: it is left as it is and stays on record", c.address, c.name);
            left++;
            restore_again = 1;
            continue;
        }
        if (!stands) {
            /* What it was a part of is gone, or is another thing now. The number is not this program's to put back. */
            log_line("change: the word at %P in %w holds %08x, but the numbers it was found among (%u of them, from %P) no longer stand beside it: "
                     "what it was part of is gone; it is left alone and is off the record", c.address, c.name, seen, c.run_shape & 0xFFu, c.run);
            changed[i] = changed[--changed_count];
            continue;
        }
        result = data_word_write(writing.handle, c.address, stretch, seen, c.before, &holds, &error);
        word_said(c.name, c.process_id, c.address, seen, c.before, result, holds, error);
        if (result == W_DONE) {
            back++;
            changed[i] = changed[--changed_count];
        } else if (result == W_OTHER) {
            changed[i] = changed[--changed_count]; /* the program's own again */
        } else {
            left++;
            restore_again = 1;
        }
    }
    writing_close();
    if (!record_write()) log_line("change: the record on storage could not be brought up to date; it names more words than are still changed");
    log_line("change: %d words put back; %d could not be and are still on record", back, left);
    writer_put(&list, "%s\t%u\t\t\t%s\r\n", left ? "not-all-restored" : "restored", (u32)back, row);
    if (left) job_item(0);
}

#endif /* RIDGE_CE */
