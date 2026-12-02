#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "story.h"
#include "ai.h"
#include "lang.h"
#include "storage.h"

/* File nay luu UTF-8. */

int storyChapter = 0;
static int cleared = 0;             /* so chuong da qua */

static const StoryText PARTS[STORY_PARTS] = {
    { "Phần 1 - Trường học",  "Part 1 - School" },
    { "Phần 2 - Khu vực",     "Part 2 - Local scene" },
    { "Phần 3 - Quốc gia",    "Part 3 - National" },
    { "Phần 4 - Thế giới",    "Part 4 - World" },
};

/* Chuong chua co loi thoai rieng: man hinh dung cau chung trong lang.c */
#define NO_TEXT { { NULL, NULL } }

static const Chapter CHAPTERS[STORY_CHAPTERS] = {
    /* ================= Phan 1 - Truong hoc ================= */
    { 0, { "Giờ ra chơi", "Recess" }, { "Tuấn", "Tuan" }, AI_EASY, TIME_15_MIN, 1,
      { { "Giờ ra chơi. Lớp ồn ào, bạn đang chán thì Tuấn chìa ra trang vở kẻ ô.",
          "Recess. The class is noisy and you are bored, until Tuan slides over a notebook." },
        { "Tuấn: Ê, làm ván caro không? Thua thì bao tao ly trà đá nhé!",
          "Tuan: Hey, wanna play caro? Loser buys the iced tea!" },
        { "Bạn chưa từng đánh caro nghiêm túc... nhưng thử thì có mất gì đâu?",
          "You have never played caro seriously... but what is there to lose?" },
        { "Mẹo: xếp 5 quân liên tiếp để thắng. Thấy Tuấn có 3-4 quân thẳng hàng thì chặn ngay!",
          "Tip: get 5 in a row to win. When Tuan lines up 3 or 4, block him right away!" } },
      { { "Tuấn: Ơ... sao mày đánh hay thế? Ván sau tao không nương tay đâu!",
          "Tuan: Wait... how are you this good? I won't go easy next time!" },
        { "Cả bàn trên quay xuống xem. Có vẻ bạn có năng khiếu thật.",
          "The kids in front turn around to watch. Maybe you really have a knack for this." } },
      { { "Tuấn: Hehe, nợ tao ly trà đá nhé! Muốn gỡ thì làm ván nữa.",
          "Tuan: Hehe, you owe me an iced tea! Want a rematch?" },
        { "Thua thì chơi lại thôi. Lần này chặn hàng 3 của Tuấn sớm hơn.",
          "Just play again. This time, block Tuan's lines of 3 earlier." } } },

    { 0, { "Thách đấu cả lớp", "Class challenge" }, { "Hải", "Hai" }, AI_EASY, TIME_15_MIN, 1,
      { { "Tin bạn thắng Tuấn lan khắp lớp, đến tai Hải - \"cao thủ caro\" của lớp.",
          "News of your win spreads, and reaches Hai - the class \"caro master\"." },
        { "Hải: Nghe nói mày mới thắng Tuấn? Thắng Tuấn thì ai chả thắng được.",
          "Hai: Heard you beat Tuan? Anyone can beat Tuan." },
        { "Hải: Đấu với tao một ván. Thua thì đừng khoe nữa nhé.",
          "Hai: Play me. If you lose, stop bragging." },
        { "Hải thích tấn công dồn dập. Đừng chỉ lo chặn, hãy tìm cơ hội phản công!",
          "Hai loves to attack. Don't just block - look for a chance to strike back!" } },
      { { "Hải: ...Được rồi, tao công nhận. Mày khá thật.",
          "Hai: ...Fine, I admit it. You're good." },
        { "Từ hôm nay, danh hiệu \"cao thủ lớp\" đã đổi chủ.",
          "From today on, the title of \"class master\" has a new owner." } },
      { { "Hải: Thấy chưa? Về tập thêm đi rồi tính.",
          "Hai: See? Go practice some more." },
        { "Hải đánh nhanh nhưng hay để hở. Thử phản công thay vì chỉ phòng thủ.",
          "Hai plays fast but leaves gaps. Try counter-attacking instead of only defending." } } },

    { 0, { "Lớp trưởng khó tính", "The strict class monitor" }, { "Lan", "Lan" }, AI_EASY, TIME_15_MIN, 1,
      { { "Giờ tự học. Bạn và Hải lén đánh caro ở cuối lớp.",
          "Study period. You and Hai are secretly playing caro at the back of the class." },
        { "Lan (lớp trưởng): Đang giờ học mà đánh caro à? Ghi tên vào sổ!",
          "Lan (class monitor): Playing caro during class? Your names go in the book!" },
        { "Lan: ...Trừ khi thắng được tôi. Tôi chưa thua ai trong lớp này cả.",
          "Lan: ...Unless you can beat me. Nobody in this class ever has." },
        { "Lan phòng thủ rất chặt. Hãy kiên nhẫn xây nhiều hướng tấn công cùng lúc.",
          "Lan defends tightly. Be patient and build threats in several directions at once." } },
      { { "Lan: Hừm... lần này tôi bỏ qua. Nhưng tuần sau có giải khối đấy.",
          "Lan: Hmm... I'll let it slide this time. But the grade tournament is next week." },
        { "Lan: Lớp mình cần người đi thi. Cậu đăng ký đi.",
          "Lan: Our class needs someone to compete. Sign up." } },
      { { "Lan: Tên cậu vào sổ nhé. Muốn xóa thì thắng tôi đã.",
          "Lan: Your name goes in the book. Beat me if you want it erased." },
        { "Lan chặn rất kỹ. Hãy tạo hai hướng đe dọa cùng lúc để cô ấy không chặn kịp.",
          "Lan blocks carefully. Make two threats at once so she can't stop both." } } },

    { 0, { "Giải khối", "Grade tournament" }, { "Khoa", "Khoa" }, AI_EASY, TIME_15_MIN, 1,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 0, { "Vô địch trường", "School champion" }, { "Đức Anh", "Duc Anh" }, AI_EASY, TIME_15_MIN, 1,
      NO_TEXT, NO_TEXT, NO_TEXT },

    /* ================= Phan 2 - Khu vuc ================= */
    { 1, { "Ông cụ công viên", "The old man in the park" }, { "Ông Tư", "Old Mr. Tu" }, AI_MEDIUM, TIME_15_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 1, { "Câu lạc bộ caro quận", "District caro club" }, { "Chị Mai", "Ms. Mai" }, AI_MEDIUM, TIME_15_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 1, { "Giải quận", "District tournament" }, { "Phong", "Phong" }, AI_MEDIUM, TIME_10_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 1, { "Kình địch xuất hiện", "A rival appears" }, { "Long", "Long" }, AI_MEDIUM, TIME_15_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 1, { "Vô địch thành phố", "City champion" }, { "Long", "Long" }, AI_MEDIUM, TIME_15_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },

    /* ================= Phan 3 - Quoc gia ================= */
    { 2, { "Trại huấn luyện", "Training camp" }, { "HLV Quang", "Coach Quang" }, AI_HARD, TIME_15_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 2, { "Giải trẻ toàn quốc", "National youth cup" }, { "Thảo", "Thao" }, AI_HARD, TIME_15_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 2, { "Thần đồng tốc độ", "The speed prodigy" }, { "Bảo \"Tia chớp\"", "Bao \"Lightning\"" }, AI_HARD, TIME_5_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 2, { "Bán kết quốc gia", "National semi-final" }, { "Long", "Long" }, AI_HARD, TIME_15_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 2, { "Vô địch quốc gia", "National champion" }, { "Minh Khôi", "Minh Khoi" }, AI_HARD, TIME_15_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },

    /* ================= Phan 4 - The gioi ================= */
    { 3, { "Giải châu Á", "Asian championship" }, { "Kenji", "Kenji" }, AI_HARD, TIME_10_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 3, { "Bậc thầy phòng thủ", "The master of defense" }, { "Ivan \"Bức tường\"", "Ivan \"The Wall\"" }, AI_HARD, TIME_10_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 3, { "Tứ kết thế giới", "World quarter-final" }, { "Carlos", "Carlos" }, AI_HARD, TIME_10_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 3, { "Bán kết - Kình địch cuối cùng", "Semi-final - The last rivalry" }, { "Long", "Long" }, AI_HARD, TIME_10_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
    { 3, { "Chung kết thế giới", "World final" }, { "Nữ hoàng Elena", "Queen Elena" }, AI_HARD, TIME_10_MIN, 0,
      NO_TEXT, NO_TEXT, NO_TEXT },
};

const Chapter *storyGet(int idx) {
    return (idx >= 0 && idx < STORY_CHAPTERS) ? &CHAPTERS[idx] : NULL;
}

const char *storyText(StoryText t) {
    const char *s = langGet() == LANG_EN ? t.en : t.vi;
    return s ? s : "";
}

const char *storyPartName(int part) {
    return (part >= 0 && part < STORY_PARTS) ? storyText(PARTS[part]) : "";
}

/* ---------------- tien trinh ---------------- */
int storyCleared(void) { return cleared; }

int storyUnlocked(int idx) { return idx >= 0 && idx < STORY_CHAPTERS && idx <= cleared; }

void storyMarkWon(int idx) {
    if (idx >= 0 && idx < STORY_CHAPTERS && idx + 1 > cleared) cleared = idx + 1;
}

void storyReset(void) { cleared = 0; }

/* Dinh dang file: 1 dong "cleared=N" (0..20). */
void storyLoad(void) {
    cleared = 0;
    FILE *f = fopen(STORY_FILE, "r");
    if (!f) return;
    char line[64];
    while (fgets(line, sizeof line, f)) {
        int n;
        if (sscanf(line, "cleared=%d", &n) == 1)
            cleared = n < 0 ? 0 : (n > STORY_CHAPTERS ? STORY_CHAPTERS : n);
    }
    fclose(f);
}

int storySave(void) {
    FILE *f = fopen(STORY_FILE, "w");
    if (!f) return SAVE_ERR_IO;
    fprintf(f, "cleared=%d\n", cleared);
    return fclose(f) == 0 ? SAVE_OK : SAVE_ERR_IO;
}
