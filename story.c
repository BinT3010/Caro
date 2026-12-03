#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "story.h"
#include "ai.h"
#include "lang.h"
#include "model.h"
#include "storage.h"
#include "utf8.h"

/* File nay luu UTF-8. */

static int cleared = 0;             /* so chuong da qua */
static char playerName[NAME_LEN];   /* ten nhan vat chinh ("" = dung ten trong Cai dat) */

static const StoryText PARTS[STORY_PARTS] = {
    { "Phần 1 - Trường học",  "Part 1 - School" },
    { "Phần 2 - Khu vực",     "Part 2 - Local scene" },
    { "Phần 3 - Quốc gia",    "Part 3 - National" },
    { "Phần 4 - Thế giới",    "Part 4 - World" },
};

/* Phan 1: hoc sinh danh tren giay vo o li 30 hang x 20 cot; cac phan sau la ban 15x15.
 * Phan 4 (giai the gioi): ban go chuan quoc te, quan den / trang dat tai giao diem (15 x 15 giao diem),
 * luat Gomoku chuan: chi DUNG 5 quan lien tiep moi thang, hang 6 quan tro len khong tinh. */
static const StoryBoard BOARDS[STORY_PARTS] = {
    { 30, 20, BOARD_STYLE_PAPER,      0, { "Giấy vở ô li 30 × 20", "Notebook paper 30 × 20" } },
    { 15, 15, BOARD_STYLE_WOOD,       0, { "Bàn gỗ câu lạc bộ 15 × 15", "Club wooden board 15 × 15" } },
    { 15, 15, BOARD_STYLE_TOURNAMENT, 0, { "Bàn thi đấu 15 × 15", "Tournament board 15 × 15" } },
    { 15, 15, BOARD_STYLE_WORLD,      1, { "Bàn gỗ chuẩn quốc tế 15 × 15", "International board 15 × 15" } },
};

const StoryBoard *storyBoard(int part) {
    return &BOARDS[(part >= 0 && part < STORY_PARTS) ? part : 0];
}

/* ---------------- nhan vat ---------------- */
static const struct { StoryText name; int color; } CHARACTERS[CH_COUNT] = {
    [CH_YOU]    = { { NULL, NULL }, 11 },                 /* ten lay tu Cai dat */
    [CH_TUAN]   = { { "Tuấn", "Tuan" }, 14 },
    [CH_HAI]    = { { "Hải", "Hai" }, 9 },
    [CH_LAN]    = { { "Lan", "Lan" }, 12 },
    [CH_KHOA]   = { { "Khoa", "Khoa" }, 9 },
    [CH_DUCANH] = { { "Đức Anh", "Duc Anh" }, 12 },
    [CH_ONGTU]  = { { "Ông Tư", "Old Mr. Tu" }, 14 },
    [CH_MAI]    = { { "Chị Mai", "Ms. Mai" }, 13 },
    [CH_PHONG]  = { { "Phong", "Phong" }, 12 },
    [CH_LONG]   = { { "Long", "Long" }, 9 },
    [CH_QUANG]  = { { "HLV Quang", "Coach Quang" }, 10 },
    [CH_THAO]   = { { "Thảo", "Thao" }, 11 },
    [CH_BAO]    = { { "Bảo \"Tia chớp\"", "Bao \"Lightning\"" }, 14 },
    [CH_KHOI]   = { { "Minh Khôi", "Minh Khoi" }, 9 },
    [CH_KENJI]  = { { "Kenji", "Kenji" }, 15 },
    [CH_IVAN]   = { { "Ivan \"Bức tường\"", "Ivan \"The Wall\"" }, 10 },
    [CH_CARLOS] = { { "Carlos", "Carlos" }, 10 },
    [CH_ELENA]  = { { "Nữ hoàng Elena", "Queen Elena" }, 13 },
};

/* ---------------- 20 chuong ---------------- */
#define L(who, vi, en) { who, { vi, en } }
#define NA CH_NARRATOR

static const Chapter CHAPTERS[STORY_CHAPTERS] = {
    /* ================= Phan 1 - Truong hoc ================= */
    { 0, { "Giờ ra chơi", "Recess" }, CH_TUAN, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Giờ ra chơi. Cả lớp ồn ào, còn bạn ngồi chống cằm nhìn ra cửa sổ.",
              "Recess. The classroom is noisy, and you sit staring out the window."),
        L(CH_TUAN, "Ê, chán thế! Làm ván caro không? Thua thì bao tao ly trà đá nhé!",
                   "Hey, bored? Wanna play caro? Loser buys the iced tea!"),
        L(CH_YOU, "Chơi thì chơi! Kẻ bảng đi.",
                  "You're on! Draw the grid."),
        L(NA, "Luật đơn giản: ai xếp được 5 quân liên tiếp (ngang, dọc hoặc chéo) trước thì thắng.",
              "The rules are simple: the first to get 5 in a row - across, down or diagonally - wins."),
        L(CH_TUAN, "Mày cầm X, đi trước đi. Tao nhường đấy!",
                   "You take X and go first. My treat!") },
      { L(CH_TUAN, "Ơ... sao mày đánh hay thế? Ván sau tao không nhường nữa đâu!",
                   "Wait... how are you this good? I'm not going easy next time!"),
        L(NA, "Mấy đứa bàn trên quay xuống xem. Có vẻ bạn có năng khiếu thật.",
              "The kids in front turn around to watch. Maybe you really have a knack for this."),
        L(CH_TUAN, "Mà khoan... tin này mà đến tai Hải thì mày toi rồi.",
                   "But wait... if Hai hears about this, you're in trouble.") },
      { L(CH_TUAN, "Hehe, nợ tao ly trà đá nhé! Muốn gỡ thì làm ván nữa.",
                   "Hehe, you owe me an iced tea! Want a rematch?"),
        L(NA, "Mẹo: thấy đối thủ có 3 quân thẳng hàng mà hai đầu còn trống thì chặn ngay.",
              "Tip: when your opponent has 3 in a row with both ends open, block it right away.") } },

    { 0, { "Thách đấu cả lớp", "Class challenge" }, CH_HAI, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Hôm sau, cả lớp xôn xao: \"Đứa mới chơi caro mà thắng được Tuấn!\"",
              "The next day, the whole class is buzzing: \"A total beginner beat Tuan at caro!\""),
        L(CH_HAI, "Nghe nói mày mới thắng Tuấn? Thắng Tuấn thì ai chả thắng được.",
                  "Heard you beat Tuan? Anyone can beat Tuan."),
        L(CH_TUAN, "Này! Tao nghe thấy đấy nhé!",
                   "Hey! I can hear you!"),
        L(CH_HAI, "Tao là cao thủ caro của lớp này. Đấu một ván, thua thì đừng khoe nữa.",
                  "I'm the caro master of this class. One game. Lose, and you stop bragging."),
        L(NA, "Hải thích tấn công dồn dập. Đừng chỉ lo chặn, hãy tìm lúc phản công.",
              "Hai loves to attack non-stop. Don't just block - look for your moment to strike back.") },
      { L(CH_HAI, "...Được rồi, tao công nhận. Mày khá thật.",
                  "...Fine. I admit it. You're good."),
        L(CH_TUAN, "Từ hôm nay, danh hiệu \"cao thủ lớp\" đổi chủ rồi nhé!",
                   "As of today, the title of \"class master\" has a new owner!") },
      { L(CH_HAI, "Thấy chưa? Về tập thêm đi rồi tính.",
                  "See? Go practice some more."),
        L(NA, "Hải đánh nhanh nhưng hay để hở phía sau. Thử phản công thay vì chỉ phòng thủ.",
              "Hai plays fast but leaves gaps behind him. Try counter-attacking instead of only defending.") } },

    { 0, { "Lớp trưởng khó tính", "The strict class monitor" }, CH_LAN, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Giờ tự học. Bạn và Hải lén đánh caro ở bàn cuối.",
              "Study period. You and Hai are secretly playing caro in the back row."),
        L(CH_LAN, "Đang giờ học mà đánh caro à? Hai cậu ghi tên vào sổ đầu bài!",
                  "Playing caro during class? Both your names are going in the book!"),
        L(CH_HAI, "Thôi xong... lớp trưởng chưa thua ai bao giờ đâu.",
                  "We're done for... the class monitor has never lost a game."),
        L(CH_LAN, "Thế này nhé: thắng được tôi thì tôi bỏ qua. Thua thì lau bảng một tuần.",
                  "Here's the deal: beat me and I'll let it go. Lose, and you clean the board for a week."),
        L(NA, "Lan phòng thủ rất chặt. Hãy kiên nhẫn dựng thế ở nhiều hướng cùng lúc.",
              "Lan defends very tightly. Be patient and build threats in several directions at once.") },
      { L(CH_LAN, "Hừm... lần này tôi bỏ qua. Nhưng tuần sau có giải caro toàn khối đấy.",
                  "Hmm... I'll let it slide this time. But the grade-wide caro tournament is next week."),
        L(CH_LAN, "Lớp mình cần người đi thi. Tôi đăng ký tên cậu rồi.",
                  "Our class needs someone to compete. I've already signed you up.") },
      { L(CH_LAN, "Khăn lau bảng ở góc lớp. Muốn xóa tên khỏi sổ thì thắng tôi đã.",
                  "The board eraser is in the corner. Want your name off the list? Beat me first."),
        L(NA, "Lan chặn từng hàng rất kỹ. Hãy tạo hai mối đe dọa cùng lúc để cô ấy không chặn kịp.",
              "Lan blocks every line carefully. Make two threats at once so she can't stop both.") } },

    { 0, { "Giải khối", "Grade tournament" }, CH_KHOA, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Sân trường sáng thứ Bảy. Hai mươi bàn caro xếp thành hàng dưới gốc phượng.",
              "Saturday morning in the schoolyard. Twenty caro tables lined up under the flame trees."),
        L(CH_LAN, "Cố lên! Lớp mình chưa bao giờ vào đến chung kết khối đâu.",
                  "Go for it! Our class has never made it to the grade final."),
        L(CH_KHOA, "Tôi là Khoa, lớp bên. Tôi đã ghi chép mọi ván cậu đánh tuần này.",
                   "I'm Khoa, from the class next door. I've taken notes on every game you played this week."),
        L(CH_KHOA, "Theo tính toán, xác suất cậu thắng là 23,7%.",
                   "By my calculations, your chance of winning is 23.7%."),
        L(CH_YOU, "Vậy để tớ làm hỏng phép tính của cậu.",
                  "Then let me ruin your math.") },
      { L(CH_KHOA, "Không thể nào... cậu đánh chẳng theo bài bản nào cả!",
                   "Impossible... you don't follow any known pattern!"),
        L(CH_KHOA, "Tôi phải cập nhật lại số liệu. Vòng sau là chung kết trường, chúc may mắn.",
                   "I need to update my data. Next up is the school final - good luck.") },
      { L(CH_KHOA, "Đúng như tính toán. Cậu hay đi lặp lại một kiểu.",
                   "Just as calculated. You keep repeating the same pattern."),
        L(NA, "Thử đổi cách mở đầu: đánh lệch khỏi trung tâm một chút để Khoa khó đoán.",
              "Try a different opening: start a little off-center so Khoa can't predict you.") } },

    { 0, { "Vô địch trường", "School champion" }, CH_DUCANH, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Chung kết toàn trường. Học sinh chen kín hành lang để xem.",
              "The school final. Students pack the hallway to watch."),
        L(CH_TUAN, "Cố lên! Cả lớp góp tiền mua trà đá ăn mừng rồi đấy!",
                   "You got this! The whole class already chipped in for victory iced tea!"),
        L(CH_DUCANH, "Anh là Đức Anh, lớp 12, đội trưởng CLB caro của trường. Ba năm liền vô địch.",
                     "I'm Duc Anh, 12th grade, captain of the school caro club. Three-time champion."),
        L(CH_DUCANH, "Năm nay là năm cuối của anh. Đừng để anh thất vọng nhé, em.",
                     "This is my last year here. Don't let me down, kid.") },
      { L(CH_DUCANH, "Ha... thua rồi. Thua em thì anh yên tâm ra trường.",
                     "Ha... I lost. At least I can graduate knowing the club's in good hands."),
        L(CH_DUCANH, "Nhưng nhớ này: ngoài kia còn nhiều người giỏi hơn nhiều.",
                     "But remember: there are far stronger players out there."),
        L(CH_DUCANH, "Chiều nào cũng có một ông cụ đánh caro ở công viên gần trường. Chưa ai thắng nổi ông ấy.",
                     "Every afternoon, an old man plays caro in the park near school. Nobody has ever beaten him.") },
      { L(CH_DUCANH, "Khá lắm, nhưng chưa đủ. Em vội quá, cứ thấy cơ hội là lao vào.",
                     "Not bad, but not enough. You're too hasty - you jump at every opening."),
        L(NA, "Đức Anh chơi chắc chắn. Đừng mở thế tấn công khi chưa chặn hết các hàng 3 của anh ấy.",
              "Duc Anh plays solid. Don't launch an attack before you've shut down all his lines of 3.") } },

    /* ================= Phan 2 - Khu vuc ================= */
    { 1, { "Ông cụ công viên", "The old man in the park" }, CH_ONGTU, AI_MEDIUM, TIME_15_MIN, 0,
      { L(NA, "Chiều tà. Dưới gốc bàng, một ông cụ đội nón lá ngồi trước bàn đá kẻ ô.",
              "Late afternoon. Under an almond tree, an old man in a conical hat sits at a stone table."),
        L(NA, "Xung quanh, mấy người lớn vừa thua ông lắc đầu bỏ đi.",
              "Around him, a few grown-ups who just lost to him walk away shaking their heads."),
        L(CH_ONGTU, "Nhà vô địch trường đấy à? Ngồi xuống đây, cháu.",
                    "So you're the school champion? Have a seat, child."),
        L(CH_ONGTU, "Ông đánh caro ở đây bốn mươi năm rồi. Để ông xem cháu có gì nào.",
                    "I've played caro in this park for forty years. Let's see what you've got."),
        L(NA, "Từ chương này không còn được đi lại. Mỗi nước đi đều phải cân nhắc.",
              "From this chapter on, undo is no longer allowed. Every move counts.") },
      { L(CH_ONGTU, "Hà hà! Lâu lắm rồi mới có người thắng được ông.",
                    "Ha ha! It's been a long time since anyone beat me."),
        L(CH_ONGTU, "Cháu có khiếu, nhưng còn non. Caro không chỉ là thắng một ván, mà là đọc được người ngồi đối diện.",
                    "You have talent, but you're still green. Caro isn't just winning a game - it's reading the person across the table."),
        L(CH_ONGTU, "Ông viết cho cháu lá thư này. Mang đến CLB caro quận, đưa cho chị Mai.",
                    "Take this letter to the district caro club. Give it to Ms. Mai.") },
      { L(CH_ONGTU, "Đừng buồn. Ông thua nhiều hơn cháu tưởng đấy.",
                    "Don't be sad. I've lost more games than you'd think."),
        L(CH_ONGTU, "Nhìn cả bàn cờ, đừng chỉ nhìn chỗ vừa đánh. Mai lại ra đây với ông.",
                    "Look at the whole board, not just your last move. Come back tomorrow.") } },

    { 1, { "Câu lạc bộ caro quận", "District caro club" }, CH_MAI, AI_MEDIUM, TIME_15_MIN, 0,
      { L(NA, "Câu lạc bộ caro quận nằm trên tầng hai nhà văn hóa, lách cách tiếng quân cờ.",
              "The district caro club is on the second floor of the community center, full of the click of pieces."),
        L(CH_MAI, "Thư của ông Tư à? Lâu lắm rồi ông ấy mới giới thiệu một người.",
                  "A letter from Mr. Tu? He hasn't recommended anyone in years."),
        L(CH_MAI, "Chị là Mai, chủ nhiệm CLB. Ở đây ai muốn vào cũng phải qua một ván kiểm tra.",
                  "I'm Mai, the club leader. Everyone who wants to join has to pass a test game."),
        L(CH_MAI, "Chị sẽ không nương tay chỉ vì em có thư đâu.",
                  "And I won't go easy on you just because you have a letter.") },
      { L(CH_MAI, "Ông Tư nói đúng. Chào mừng em đến với CLB!",
                  "Mr. Tu was right. Welcome to the club!"),
        L(CH_MAI, "Tháng sau có giải caro cấp quận. Chị ghi tên em luôn nhé.",
                  "The district tournament is next month. I'm putting your name down.") },
      { L(CH_MAI, "Chưa đạt. Nhưng em đánh có hồn đấy. Thử lại đi.",
                  "Not yet. But you play with heart. Try again."),
        L(NA, "Chị Mai thích kéo ván cờ dài. Đừng nóng vội, chờ chị ấy để lộ sơ hở.",
              "Ms. Mai likes long games. Don't rush - wait for her to slip.") } },

    { 1, { "Giải quận", "District tournament" }, CH_PHONG, AI_MEDIUM, TIME_10_MIN, 0,
      { L(NA, "Giải caro cấp quận. Lần đầu tiên bạn thi đấu có đồng hồ: mỗi bên 10 phút.",
              "The district tournament. Your first match with a chess clock: 10 minutes per side."),
        L(CH_PHONG, "Mày là đứa mới vào CLB à? Tao là Phong, vô địch quận hai năm liền!",
                    "You're the new kid at the club? I'm Phong, two-time district champion!"),
        L(CH_PHONG, "Tao đánh nhanh lắm. Cẩn thận kẻo hết giờ mà chưa kịp nghĩ!",
                    "I play fast. Careful you don't run out of time before you can think!"),
        L(CH_MAI, "Bình tĩnh. Đồng hồ chỉ chạy trong lượt của em thôi.",
                  "Stay calm. Your clock only runs during your own turn.") },
      { L(CH_PHONG, "Không... không thể nào! Năm sau tao sẽ đòi lại!",
                    "No... no way! I'll take it back next year!"),
        L(CH_MAI, "Vô địch quận rồi! Chị tự hào về em lắm.",
                  "District champion! I'm so proud of you."),
        L(NA, "Ở góc phòng, một cậu bạn lạnh lùng khoanh tay đứng nhìn bạn từ đầu đến cuối.",
              "In the corner, a cold-eyed boy has been watching you the whole time, arms folded.") },
      { L(CH_PHONG, "Ha! Chậm quá! Về luyện thêm đi!",
                    "Ha! Too slow! Go practice!"),
        L(NA, "Đừng để Phong ép nhịp. Nước nào nguy hiểm thì cứ suy nghĩ, bạn còn nhiều thời gian.",
              "Don't let Phong set the pace. Take your time on the dangerous moves - you have plenty of clock.") } },

    { 1, { "Kình địch xuất hiện", "A rival appears" }, CH_LONG, AI_MEDIUM, TIME_15_MIN, 0,
      { L(CH_LONG, "Thắng được Phong thì có gì đáng tự hào.",
                   "Beating Phong is nothing to be proud of."),
        L(CH_LONG, "Tôi là Long, vô địch quận bên cạnh. Tháng sau giải thành phố, chúng ta sẽ gặp nhau.",
                   "I'm Long, champion of the next district. We'll meet at the city tournament next month."),
        L(CH_LONG, "Nhưng tôi muốn biết trước cậu có xứng không. Một ván. Ngay bây giờ.",
                   "But I want to know if you're worth it. One game. Right now."),
        L(NA, "Long tính toán rất sâu và gần như không bao giờ mắc lỗi.",
              "Long calculates deeply and almost never makes a mistake.") },
      { L(CH_LONG, "...Ăn may thôi.",
                   "...Just luck."),
        L(CH_LONG, "Giải thành phố. Lúc đó tôi sẽ không để thua lần nữa.",
                   "The city tournament. I won't lose again."),
        L(CH_YOU, "Tớ sẽ chờ.",
                  "I'll be waiting.") },
      { L(CH_LONG, "Yếu. Đừng làm mất thời gian của tôi.",
                   "Weak. Don't waste my time."),
        L(NA, "Long luôn đáp trả đúng chỗ. Hãy dựng thế ở góc khuất trước khi cậu ấy nhận ra.",
              "Long always answers in the right place. Build your threats in a quiet corner before he notices.") } },

    { 1, { "Vô địch thành phố", "City champion" }, CH_LONG, AI_MEDIUM, TIME_15_MIN, 0,
      { L(NA, "Chung kết giải caro thành phố. Khán phòng chật kín, có cả máy quay truyền hình.",
              "The city championship final. The hall is packed, and there's even a TV camera."),
        L(NA, "Ở hàng ghế đầu: Tuấn, Lan, chị Mai... và ông Tư với chiếc nón lá quen thuộc.",
              "In the front row: Tuan, Lan, Ms. Mai... and Mr. Tu in his familiar conical hat."),
        L(CH_LONG, "Như đã hẹn. Hôm nay tôi không còn đánh giá thấp cậu nữa.",
                   "As promised. Today, I won't underestimate you."),
        L(CH_ONGTU, "Bình tĩnh mà đánh, cháu. Đọc người, rồi mới đọc cờ.",
                    "Play calmly, child. Read the person, then read the board.") },
      { L(CH_LONG, "Lần này tôi thua. Nhưng ở giải quốc gia, tôi sẽ đòi lại.",
                   "I lost this time. But at the national championship, I'll take it back."),
        L(CH_ONGTU, "Ông tự hào về cháu.",
                    "I'm proud of you."),
        L(NA, "Sau trận, một người đàn ông đội mũ lưỡi trai tiến lại: huấn luyện viên đội tuyển trẻ quốc gia.",
              "After the match, a man in a baseball cap walks over: the coach of the national youth team.") },
      { L(CH_LONG, "Tôi đã nói rồi. Tôi không thua hai lần.",
                   "I told you. I don't lose twice."),
        L(NA, "Long đã nghiên cứu lối đánh của bạn. Hãy thử cách mở đầu mà cậu ấy chưa từng thấy.",
              "Long has studied your style. Try an opening he has never seen.") } },

    /* ================= Phan 3 - Quoc gia ================= */
    { 2, { "Trại huấn luyện", "Training camp" }, CH_QUANG, AI_HARD, TIME_15_MIN, 0,
      { L(CH_QUANG, "Thầy là Quang, huấn luyện viên đội tuyển trẻ. Thầy đã xem trận chung kết của em.",
                    "I'm Coach Quang, head of the national youth team. I watched your final."),
        L(CH_QUANG, "Trại huấn luyện có mười người. Chỉ ba người được đi giải toàn quốc.",
                    "Ten players at this camp. Only three go to the national championship."),
        L(CH_QUANG, "Muốn có suất, thắng thầy một ván.",
                    "Want a spot? Beat me in one game."),
        L(NA, "Từ phần này, đối thủ biết tung chuỗi nước \"đánh 4\" ép bạn phải chặn liên tục.",
              "From now on, opponents can chain forcing \"four\" moves that leave you no choice but to block.") },
      { L(CH_QUANG, "Tốt. Rất tốt. Em có tố chất của một nhà vô địch.",
                    "Good. Very good. You have the makings of a champion."),
        L(CH_QUANG, "Tuần sau là giải trẻ toàn quốc. Chuẩn bị đi.",
                    "The national youth cup is next week. Get ready.") },
      { L(CH_QUANG, "Em thấy chuỗi nước 4 của thầy quá muộn. Phải chặn từ khi nó mới là hàng 3.",
                    "You saw my chain of fours too late. Stop it while it's still a line of 3.") } },

    { 2, { "Giải trẻ toàn quốc", "National youth cup" }, CH_THAO, AI_HARD, TIME_15_MIN, 0,
      { L(NA, "Giải trẻ toàn quốc. Kỳ thủ từ khắp ba miền tụ về Hà Nội.",
              "The national youth cup. Players from all over the country gather in Hanoi."),
        L(CH_THAO, "Chào bạn! Mình là Thảo, từ Đà Nẵng. Mình nghe nói về bạn nhiều lắm!",
                   "Hi! I'm Thao, from Da Nang. I've heard so much about you!"),
        L(CH_THAO, "Mình đánh chậm thôi, nhưng mình không bỏ sót nước nào đâu nhé.",
                   "I play slowly, but I never miss a move.") },
      { L(CH_THAO, "Hay quá! Ván này mình học được nhiều lắm. Cảm ơn bạn!",
                   "That was amazing! I learned so much from this game. Thank you!"),
        L(CH_THAO, "Vòng sau bạn gặp Bảo \"Tia chớp\". Cẩn thận đồng hồ nhé!",
                   "Next round you face Bao \"Lightning\". Watch your clock!") },
      { L(CH_THAO, "Mình gặp may thôi! Làm ván nữa nhé?",
                   "I just got lucky! One more game?"),
        L(NA, "Thảo rất kiên nhẫn. Đừng mở quá nhiều hướng cùng lúc mà không giữ được hướng nào.",
              "Thao is very patient. Don't open too many fronts at once without holding any of them.") } },

    { 2, { "Thần đồng tốc độ", "The speed prodigy" }, CH_BAO, AI_HARD, TIME_5_MIN, 0,
      { L(CH_BAO, "Tớ là Bảo, mọi người gọi là \"Tia chớp\". Tớ chưa bao giờ nghĩ quá 3 giây!",
                  "I'm Bao - everyone calls me \"Lightning\". I never think longer than 3 seconds!"),
        L(CH_BAO, "Trận này mỗi bên chỉ 5 phút. Với tớ, thế là thừa!",
                  "Only 5 minutes per side this match. For me, that's plenty!"),
        L(NA, "Chỉ 5 phút cho cả ván. Hết giờ là thua, kể cả khi đang thắng thế.",
              "Just 5 minutes for the whole game. Run out of time and you lose, even if you're winning.") },
      { L(CH_BAO, "Nhanh mà không chắc thì cũng vô ích... Bài học xương máu!",
                  "Fast but careless is useless... Lesson learned!"),
        L(CH_BAO, "Bán kết cậu gặp Long. Cậu ta đang chờ cậu đấy.",
                  "In the semi-final you face Long. He's been waiting for you.") },
      { L(CH_BAO, "Chậm quá, chậm quá! Tia chớp không bao giờ đợi!",
                  "Too slow, too slow! Lightning never waits!"),
        L(NA, "Đừng nghĩ lâu ở những nước dễ. Hãy để dành thời gian cho lúc thế cờ căng thẳng.",
              "Don't spend long on easy moves. Save your time for the tense moments.") } },

    { 2, { "Bán kết quốc gia", "National semi-final" }, CH_LONG, AI_HARD, TIME_15_MIN, 0,
      { L(NA, "Bán kết toàn quốc. Đối thủ là người bạn biết rõ hơn ai hết.",
              "The national semi-final. Your opponent is someone you know better than anyone."),
        L(CH_LONG, "Tôi đã tập luyện mỗi ngày kể từ trận thua ở giải thành phố.",
                   "I've trained every day since losing at the city championship."),
        L(CH_LONG, "Hôm nay tôi không chỉ muốn thắng. Tôi muốn chứng minh trận đó là may mắn.",
                   "Today I don't just want to win. I want to prove that game was luck."),
        L(CH_YOU, "Thế thì đánh thôi, Long.",
                  "Then let's play, Long.") },
      { L(CH_LONG, "Cậu mạnh thật. Tôi thừa nhận.",
                   "You really are strong. I admit it."),
        L(CH_LONG, "Chung kết phải thắng đấy. Đừng để tôi thua một người tầm thường.",
                   "Win the final. Don't make me the guy who lost to a nobody.") },
      { L(CH_LONG, "Bây giờ thì hòa nhau rồi. Đứng dậy đi, đánh lại.",
                   "Now we're even. Get up. Play again."),
        L(NA, "Long đã sửa hết điểm yếu cũ. Hãy kiên nhẫn chờ cậu ấy mạo hiểm.",
              "Long has fixed his old weaknesses. Be patient and wait for him to take a risk.") } },

    { 2, { "Vô địch quốc gia", "National champion" }, CH_KHOI, AI_HARD, TIME_15_MIN, 0,
      { L(NA, "Chung kết toàn quốc, truyền hình trực tiếp. Người thắng sẽ đại diện Việt Nam thi đấu quốc tế.",
              "The national final, broadcast live. The winner represents Vietnam internationally."),
        L(CH_KHOI, "Minh Khôi, vô địch quốc gia ba năm liền. Hân hạnh.",
                   "Minh Khoi, three-time national champion. A pleasure."),
        L(CH_KHOI, "Cậu đi được đến đây là giỏi rồi. Nhưng chuyện cổ tích kết thúc ở đây thôi.",
                   "Making it this far is impressive. But the fairy tale ends here.") },
      { L(CH_KHOI, "...Bốn năm rồi tôi chưa thua ai. Cậu xứng đáng.",
                   "...I haven't lost in four years. You earned this."),
        L(CH_QUANG, "Vô địch quốc gia! Chuẩn bị hành lý đi, em sẽ đến Giải vô địch châu Á.",
                    "National champion! Pack your bags - you're going to the Asian Championship.") },
      { L(CH_KHOI, "Đáng tiếc. Cậu còn quá nhiều kẽ hở.",
                   "A pity. You still have too many holes."),
        L(NA, "Khôi rất giỏi giăng bẫy. Trước khi chặn, hãy xem nước chặn đó có mở đường cho cậu ấy không.",
              "Khoi loves traps. Before you block, check whether the block sets up his next threat.") } },

    /* ================= Phan 4 - The gioi ================= */
    { 3, { "Giải châu Á", "Asian championship" }, CH_KENJI, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Tokyo. Lần đầu tiên bạn thi đấu ở nước ngoài.",
              "Tokyo. Your first tournament abroad."),
        L(CH_QUANG, "Nghe kỹ này: giải quốc tế đánh theo luật Gomoku chuẩn. Phải ĐÚNG 5 quân liên tiếp mới thắng, hàng 6 quân trở lên không tính!",
                    "Listen carefully: international events use standard Gomoku rules. Only EXACTLY five in a row wins - six or more doesn't count!"),
        L(CH_QUANG, "Bàn cũng khác: bàn gỗ 15 x 15, quân đen trắng đặt ở giao điểm các đường. Đen đi trước, em cầm quân đen.",
                    "The board is different too: a 15 x 15 wooden board, black and white stones on the intersections. Black moves first - you play black."),
        L(NA, "Mẹo: nước làm hàng của bạn thành 6 quân không phải nước thắng. Ngược lại, hàng 4 của đối thủ mà nước tiếp theo chỉ thành 6 quân thì không cần chặn.",
              "Tip: a move that makes your line six long is not a winning move. And an opponent's four that can only become six doesn't need blocking."),
        L(CH_KENJI, "Xin chào. Tôi là Kenji, đến từ Nhật Bản. Rất mong được học hỏi từ bạn.",
                    "Hello. I'm Kenji, from Japan. I look forward to learning from you."),
        L(CH_KENJI, "Ở quê tôi, trò này gọi là Gomoku. Tôi đã chơi nó từ năm lên năm tuổi.",
                    "In my country, this game is called Gomoku. I've played it since I was five.") },
      { L(CH_KENJI, "Một ván cờ đẹp. Cảm ơn bạn.",
                    "A beautiful game. Thank you."),
        L(CH_KENJI, "Vòng sau bạn sẽ gặp Ivan. Người ta gọi anh ấy là \"Bức tường\".",
                    "In the next round you'll face Ivan. They call him \"The Wall\".") },
      { L(CH_KENJI, "Cảm ơn vì ván đấu. Xin hãy thử lại.",
                    "Thank you for the game. Please, try again."),
        L(NA, "Kenji cân bằng cả công lẫn thủ. Hãy giành thế chủ động ngay từ đầu.",
              "Kenji balances attack and defense perfectly. Take the initiative from the very start.") } },

    { 3, { "Bậc thầy phòng thủ", "The master of defense" }, CH_IVAN, AI_HARD, TIME_10_MIN, 0,
      { L(CH_IVAN, "Ivan. Từ Nga.",
                   "Ivan. From Russia."),
        L(CH_IVAN, "Ba năm nay, chưa ai xếp được 5 quân trước mặt tôi.",
                   "For three years, no one has made five in a row against me."),
        L(NA, "Điện thoại rung. Tin nhắn từ ông Tư: \"Tường nào cũng có kẽ hở. Tìm nó.\"",
              "Your phone buzzes. A message from Mr. Tu: \"Every wall has a crack. Find it.\""),
        L(NA, "Ivan chặn mọi hàng 3. Hãy tạo nhiều mối đe dọa nhỏ cho đến khi anh ấy không chặn kịp.",
              "Ivan blocks every line of 3. Build many small threats until he can't cover them all.") },
      { L(CH_IVAN, "...Bức tường đã sụp.",
                   "...The wall has fallen."),
        L(CH_IVAN, "Tốt. Đi tiếp đi. Đừng thua ai khác.",
                   "Good. Go on. Don't lose to anyone else.") },
      { L(CH_IVAN, "Chưa đủ.",
                   "Not enough."),
        L(NA, "Đừng đánh vào chỗ Ivan đang canh. Hãy mở thế ở phía bên kia bàn cờ.",
              "Don't attack where Ivan is guarding. Open a new front on the other side of the board.") } },

    { 3, { "Tứ kết thế giới", "World quarter-final" }, CH_CARLOS, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Giải vô địch caro thế giới tại Paris. Tám kỳ thủ mạnh nhất hành tinh.",
              "The Caro World Championship in Paris. The eight strongest players on the planet."),
        L(CH_CARLOS, "Olá! Tôi là Carlos, đến từ Brazil! Năm ngoái tôi là á quân thế giới!",
                     "Olá! I'm Carlos, from Brazil! Last year I was world runner-up!"),
        L(CH_CARLOS, "Caro cũng như bóng đá: có vui thì mới đánh hay! Nào, chơi thôi!",
                     "Caro is like football: you play your best when you're having fun! Let's go!") },
      { L(CH_CARLOS, "Bạn đánh cứ như đang khiêu vũ vậy! Tuyệt vời!",
                     "You play like a dancer! Fantastic!"),
        L(CH_CARLOS, "Bán kết của bạn là Long à? Hai người Việt Nam gặp nhau, hay đấy!",
                     "Your semi-final is against Long? Two Vietnamese players - how exciting!") },
      { L(CH_CARLOS, "Ha ha! Đừng buồn, bạn ơi! Ván nữa nhé!",
                     "Ha ha! Don't be sad, my friend! Another one!"),
        L(NA, "Carlos tấn công ngẫu hứng nhưng rất nguy hiểm. Đừng để anh ấy có hai hàng 3 cùng lúc.",
              "Carlos attacks on instinct, and it's dangerous. Never let him get two open threes at once.") } },

    { 3, { "Bán kết - Kình địch cuối cùng", "Semi-final - The last rivalry" }, CH_LONG, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Bán kết thế giới. Long cũng đã vượt qua mọi đối thủ để đến được đây.",
              "The world semi-final. Long has also beaten everyone to get here."),
        L(CH_LONG, "Ba lần gặp, ba lần tôi thua cậu.",
                   "Three games, three losses to you."),
        L(CH_LONG, "Nhưng nhờ cậu mà tôi mới đến được đây. Lần này, tôi sẽ đánh bằng tất cả những gì tôi có.",
                   "But you're the reason I made it this far. This time, I'm giving it everything I have."),
        L(CH_YOU, "Tớ cũng vậy. Đánh một ván thật đẹp nhé.",
                  "So am I. Let's make it a great game.") },
      { L(CH_LONG, "...Thua rồi. Lần này thì tôi không tiếc.",
                   "...I lost. And this time, I have no regrets."),
        L(CH_LONG, "Đi đi. Mang chiếc cúp về cho cả hai chúng ta.",
                   "Go. Bring that trophy home for both of us.") },
      { L(CH_LONG, "Cuối cùng cũng thắng được cậu. Nhưng tôi muốn gặp cậu ở phong độ tốt nhất. Đánh lại.",
                   "Finally, I beat you. But I want you at your best. Again."),
        L(NA, "Long hiểu bạn hơn ai hết. Hãy chơi theo cách cậu ấy không ngờ tới.",
              "Long knows you better than anyone. Play in a way he would never expect.") } },

    { 3, { "Chung kết thế giới", "World final" }, CH_ELENA, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Chung kết thế giới. Cả khán phòng im phăng phắc.",
              "The world final. The entire hall falls silent."),
        L(NA, "Trên khán đài, Tuấn giơ cao tấm bảng: \"VÔ ĐỊCH ĐI! (VẪN NỢ TAO LY TRÀ ĐÁ)\"",
              "In the stands, Tuan holds up a sign: \"GO WIN IT! (YOU STILL OWE ME AN ICED TEA)\""),
        L(CH_ELENA, "Ta là Elena. Năm năm giữ ngôi vô địch thế giới.",
                    "I am Elena. Five years as world champion."),
        L(CH_ELENA, "Ngươi đã đi một chặng đường dài, từ trang vở ô li đến tận đây. Hãy cho ta thấy nó đáng giá.",
                    "You've come a long way, from a school notebook to this stage. Show me it was worth it."),
        L(CH_ONGTU, "Đọc người, rồi đọc cờ. Ông tin cháu.",
                    "Read the person, then read the board. I believe in you.") },
      { L(CH_ELENA, "...Một ván cờ tuyệt đẹp. Ngôi vương là của ngươi.",
                    "...A magnificent game. The crown is yours."),
        L(CH_ONGTU, "Bốn mươi năm đánh caro ở công viên... và ông đã được thấy ngày này.",
                    "Forty years of caro in the park... and I lived to see this day."),
        L(CH_TUAN, "Vô địch thế giới rồi nhé! Giờ thì bao tao ly trà đá được chưa?",
                   "World champion! So, are you finally buying me that iced tea?") },
      { L(CH_ELENA, "Chưa phải lúc. Nhưng ngươi đã đến rất gần rồi.",
                    "Not yet. But you came very close."),
        L(NA, "Elena không có điểm yếu rõ ràng. Hãy dùng tất cả những gì bạn đã học qua 19 trận trước.",
              "Elena has no obvious weakness. Use everything you've learned in the last 19 matches.") } },
};

#undef L
#undef NA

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

const char *storyCharName(int who) {
    if (who == CH_YOU) return storyPlayerName();
    if (who <= CH_YOU || who >= CH_COUNT) return "";
    return storyText(CHARACTERS[who].name);
}

int storyCharColor(int who) {
    return (who >= 0 && who < CH_COUNT) ? CHARACTERS[who].color : 7;
}

int storyLineCount(const StoryLine *lines, int max) {
    int n = 0;
    while (n < max && lines[n].text.vi) n++;
    return n;
}

/* ---------------- ngat dong ---------------- */
int storyWrap(const char *text, int width, int maxRows, int start[], int len[]) {
    int rows = 0;
    const char *p = text;
    while (*p == ' ') p++;
    while (*p) {
        /* tim diem ngat: di toi da `width` ky tu, nho vi tri dau cach cuoi cung */
        const char *q = p, *lastSpace = NULL;
        int cols = 0;
        unsigned cp;
        while (*q && cols < width) {
            int n = utf8Decode(q, &cp);
            if (cp == ' ') lastSpace = q;
            q += n;
            cols++;
        }
        const char *end = q, *next = q;
        if (*q && *q != ' ' && lastSpace) {       /* dang o giua 1 tu: lui ve dau cach */
            end = lastSpace;
            next = lastSpace + 1;
        }
        while (end > p && end[-1] == ' ') end--;  /* bo dau cach cuoi dong */
        if (rows < maxRows) {
            start[rows] = (int)(p - text);
            len[rows] = (int)(end - p);
        }
        rows++;
        p = next;
        while (*p == ' ') p++;
    }
    return rows;
}

/* ---------------- ten nhan vat chinh ---------------- */
const char *storyPlayerName(void) { return playerName[0] ? playerName : settings.name[0]; }

void storySetPlayerName(const char *typed) {
    const char *p = typed ? typed : "";
    while (*p == ' ') p++;
    if (*p == '\0') return;                    /* bo trong: giu ten cu */
    sanitizeName(playerName, typed);
}

/* ---------------- tien trinh ---------------- */
int storyCleared(void) { return cleared; }

int storyUnlocked(int idx) { return idx >= 0 && idx < STORY_CHAPTERS && idx <= cleared; }

void storyMarkWon(int idx) {
    if (idx >= 0 && idx < STORY_CHAPTERS && idx + 1 > cleared) cleared = idx + 1;
}

void storyReset(void) { cleared = 0; }

/* Dinh dang file: dong "cleared=N" (0..20) va (neu da dat) dong "name=<ten nhan vat chinh>". */
void storyLoad(void) {
    cleared = 0;
    playerName[0] = '\0';
    FILE *f = fopen(STORY_FILE, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        int n;
        line[strcspn(line, "\r\n")] = '\0';
        if (sscanf(line, "cleared=%d", &n) == 1)
            cleared = n < 0 ? 0 : (n > STORY_CHAPTERS ? STORY_CHAPTERS : n);
        else if (strncmp(line, "name=", 5) == 0)
            storySetPlayerName(line + 5);
    }
    fclose(f);
}

int storySave(void) {
    FILE *f = fopen(STORY_FILE, "w");
    if (!f) return SAVE_ERR_IO;
    fprintf(f, "cleared=%d\n", cleared);
    if (playerName[0]) fprintf(f, "name=%s\n", playerName);
    return fclose(f) == 0 ? SAVE_OK : SAVE_ERR_IO;
}
