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
    { "Phần 1 - Làng Khởi Đầu", "Part 1 - Dawn Village" },
    { "Phần 2 - Rừng Sương Mù", "Part 2 - Misty Forest" },
    { "Phần 3 - Vương Đô",      "Part 3 - Royal Capital" },
    { "Phần 4 - Hắc Long Sơn",  "Part 4 - Dragon Peak" },
};

/* Phan 1: ban caro 15x15 vach bang que tren nen dat (chuong 1: duoi goc soi; chuong 2-5: nen dat lang Khoi Dau);
 * Phan 2: ban go soi co cua lao an si tang; Phan 3-4: ban da khac rune / da Hac Long (15x15, quan da den/trang).
 * Moi phan deu luat caro thuong: 5 quan lien tiep tro len la thang. */
static const StoryBoard BOARDS[STORY_PARTS] = {
    { 15, 15, BOARD_STYLE_GROUND,     0, { "Nền đất làng Khởi Đầu 15 × 15", "Dawn Village dirt 15 × 15" } },
    { 15, 15, BOARD_STYLE_WOOD,       0, { "Bàn gỗ sồi cổ 15 × 15", "Ancient oak board 15 × 15" } },
    { 15, 15, BOARD_STYLE_TOURNAMENT, 0, { "Bàn đá khắc rune 15 × 15", "Runestone board 15 × 15" } },
    { 15, 15, BOARD_STYLE_TOURNAMENT, 0, { "Bàn đá Hắc Long 15 × 15", "Dragon stone board 15 × 15" } },
};

const StoryBoard *storyBoard(int part) {
    return &BOARDS[(part >= 0 && part < STORY_PARTS) ? part : 0];
}

/* Chuong 1 (le hoi duoi goc soi): Jin lay que vach ban co 15 x 15 ngay tren nen dat. */
static const StoryBoard GROUND_BOARD = { 15, 15, BOARD_STYLE_GROUND, 0, { "Nền đất dưới gốc sồi 15 × 15", "Dirt under the old oak 15 × 15" } };

const StoryBoard *storyChapterBoard(int idx) {
    if (idx == 0) return &GROUND_BOARD;
    const Chapter *ch = storyGet(idx);
    return storyBoard(ch ? ch->part : 0);
}

/* ---------------- nhan vat ---------------- */
static const struct { StoryText name; int color; } CHARACTERS[CH_COUNT] = {
    [CH_YOU]         = { { NULL, NULL }, 11 },                 /* ten dat khi vao cot truyen */
    [CH_JIN]         = { { "Jin", "Jin" }, 14 },
    [CH_KRAG]        = { { "Krag", "Krag" }, 6 },
    [CH_EITRI]       = { { "Eitri", "Eitri" }, 12 },
    [CH_MERLIN]      = { { "Merlin", "Merlin" }, 13 },
    [CH_KNIGHT]      = { { "Kỵ sĩ áo đen", "The Black Knight" }, 8 },
    [CH_HERMIT]      = { { "Ẩn sĩ", "The Hermit" }, 10 },
    [CH_IGNEEL]      = { { "Igneel", "Igneel" }, 12 },
    [CH_FAIRY]       = { { "Tiên nữ", "The Fairy" }, 11 },
    [CH_LANG]        = { { "Lang (dạng sói)", "Lang (wolf form)" }, 7 },
    [CH_ARTHUR]      = { { "Đội trưởng Arthur", "Captain Arthur" }, 10 },
    [CH_RONIN]       = { { "Ronin", "Ronin" }, 13 },
    [CH_FLASHY]      = { { "Flashy", "Flashy" }, 14 },
    [CH_ESCANOR]     = { { "Escanor", "Escanor" }, 9 },
    [CH_YAMI]        = { { "Đại pháp sư Yami", "Archmage Yami" }, 5 },
    [CH_KENJI]       = { { "Kenji", "Kenji" }, 15 },
    [CH_SUNG]       = { { "Sung", "Sung" }, 9 },
    [CH_PRINCESS]    = { { "Công chúa", "The Princess" }, 13 },
    [CH_DRAGON]      = { { "Hỏa Long", "Fire Dragon" }, 4 },
    [CH_KING]        = { { "Nhà vua", "The King" }, 14 },
    [CH_MERLIN_DARK] = { { "Merlin", "Merlin" }, 5 }, /* dang bi dieu khien: chi khac hinh */
    [CH_LANG_MAN]    = { { "Lang", "Lang" }, 7 },
};

/* ---------------- 20 chuong (moi chuong = 1 dem truoc trang mau) ---------------- */
#define L(who, vi, en) { who, { vi, en } }
#define NA CH_NARRATOR

static const Chapter CHAPTERS[STORY_CHAPTERS] = {
    /* ================= Phan 1 - Lang Yami Dau ================= */
    { 0, { "Lời thề dưới gốc sồi", "The oath under the oak" }, CH_JIN, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Lễ hội Trăng Rằm ở làng Khởi Đầu. Đèn lồng giăng khắp lối, tiếng trống vang tới tận đồi xa.",
              "The Full Moon Festival in Dawn Village. Lanterns line every path and drums echo to the far hills."),
        L(CH_JIN, "Ê tân binh! Tối nay ai thắng caro dưới gốc sồi thì được cầm cờ rước đèn. Dám không?",
                 "Hey, rookie! Whoever wins caro under the old oak tonight carries the festival banner. You in?"),
        L(CH_YOU, "Dám chứ. Bày bàn đi, Jin.",
                  "You bet. Set up the board, Jin."),
        L(NA, "Jin nhặt một cành cây khô, vạch luôn bàn cờ 15 × 15 xuống nền đất dưới gốc sồi.",
              "Jin picks up a dry stick and scratches a 15 × 15 board right into the dirt under the oak."),
        L(NA, "Ở vương quốc Caro, năm quân thẳng hàng là một Ấn Ngũ Tinh - phép thuật mạnh nhất từng có. Ai xếp đủ năm quân trước thì thắng.",
              "In the Kingdom of Caro, five in a row forms a Five-Star Seal, the strongest magic there is. First to line up five wins."),
        L(CH_JIN, "Nói trước nhé: ai thắng thì phải thề sau này làm hiệp sĩ bảo vệ công chúa đấy!",
                 "Fair warning: the winner has to swear to become a knight and guard the princess someday!"),
        L(CH_YOU, "Thề thì thề. Ta đi trước!",
                  "Deal. I'll go first!") },
      { L(CH_JIN, "Chịu thua! Được rồi, ngài hiệp sĩ tương lai, lời thề là của cậu.",
                 "I give up! Fine, future knight - the oath is yours."),
        L(NA, "Đúng lúc ấy, mặt trăng trên đầu bỗng chuyển sang màu đỏ như máu. Tiếng trống lễ hội tắt lịm.",
              "At that very moment, the moon above turns blood red. The festival drums fall silent."),
        L(CH_JIN, "Khoan... nhìn kìa. Có thứ gì đang bay về phía hoàng cung!",
                 "Wait... look. Something is flying toward the palace!") },
      { L(CH_JIN, "Haha, chưa đủ trình làm hiệp sĩ đâu! Đấu lại đi.",
                 "Haha, not knight material yet! Again."),
        L(NA, "Mẹo: đối thủ có 3 quân thẳng hàng mà hai đầu còn trống thì phải chặn ngay.",
              "Tip: when your opponent has 3 in a row with both ends open, block it at once.") } },

    { 0, { "Đêm lửa đỏ", "Night of red fire" }, CH_KRAG, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Một tiếng gầm xé toạc bầu trời. Hỏa Long sà xuống hoàng cung, rồi bay vút về phía Hắc Long Sơn.",
              "A roar tears the sky apart. The Fire Dragon swoops onto the palace, then soars off toward Dragon Peak."),
        L(NA, "Từ xa vọng lại tiếng kêu: \"Công chúa! Rồng bắt công chúa rồi!\"",
              "A cry rings out in the distance: \"The princess! The dragon took the princess!\""),
        L(CH_JIN, "Làng cháy rồi! Mọi người chạy đi!",
                 "The village is burning! Everyone run!"),
        L(CH_KRAG, "Hehe, loạn thế này thì nhà ai cũng bỏ ngỏ. Túi vàng này là của Krag ta!",
                 "Heh, in all this chaos every house is wide open. This bag of gold belongs to Krag!"),
        L(CH_YOU, "Bỏ xuống! Đó là tiền của bà cụ bán bánh!",
                  "Put it down! That's the old baker's money!"),
        L(CH_KRAG, "Muốn lấy lại thì thắng ta một ván. Ta từng là lính hoàng gia đấy, nhóc!",
                 "Want it back? Beat me at caro. I used to be a royal soldier, kid!") },
      { L(CH_KRAG, "Ặc... thằng nhóc này! Được rồi, trả đây, trả đây!",
                 "Ugh... this kid! Fine, take it, take it!"),
        L(CH_KRAG, "Nhưng nói cho mà biết: con rồng đó không tự đến đâu. Ta thấy có kẻ mặc áo choàng thắp nến trên tháp canh.",
                 "But listen: that dragon didn't come on its own. I saw someone in a cloak lighting candles on the watchtower."),
        L(NA, "Có kẻ triệu hồi rồng? Bạn siết chặt nắm tay. Đêm nay, mọi thứ đã thay đổi.",
              "Someone summoned the dragon? You clench your fists. Tonight, everything has changed.") },
      { L(CH_KRAG, "Hà! Lính đào ngũ vẫn hơn nhóc con.",
                 "Ha! A deserter still beats a brat."),
        L(NA, "Mẹo: đừng chỉ chặn. Tạo được hàng 4 thì đối thủ buộc phải chặn - hãy giành thế chủ động.",
              "Tip: don't only block. Making four forces your opponent to answer - take the initiative.") } },

    { 0, { "Thanh kiếm của cha", "Father's sword" }, CH_EITRI, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Sáng hôm sau, làng tan hoang. Bạn tìm đến lò rèn của ông Eitri, người đã nuôi bạn từ nhỏ.",
              "Next morning, the village lies in ruins. You go to the forge of old Eitri, who raised you."),
        L(CH_YOU, "Ông ơi, cháu phải đi cứu công chúa. Cháu cần một thanh kiếm.",
                  "Grandpa, I have to rescue the princess. I need a sword."),
        L(NA, "Ông Eitri im lặng hồi lâu, rồi mở chiếc rương gỗ cũ phủ đầy bụi.",
              "Old Eitri is silent for a long time, then opens an old dusty chest."),
        L(CH_EITRI, "Đây là kiếm của cha cháu, Hiệp sĩ Sung. Mười năm trước nó đi đánh rồng và không bao giờ trở về.",
                   "This was your father's sword - Sir Sung. Ten years ago he went to fight the dragon and never came back."),
        L(CH_EITRI, "Ông không muốn mất thêm ai nữa. Muốn cầm thanh kiếm này, cháu phải thắng ông.",
                   "I won't lose anyone else. If you want this sword, you'll have to beat me."),
        L(CH_YOU, "Cháu sẽ thắng. Vì cha, và vì công chúa.",
                  "I will. For my father, and for the princess.") },
      { L(CH_EITRI, "Nước đi cuối ấy... y hệt cha cháu ngày xưa.",
                   "That last move... just like your father used to play."),
        L(CH_EITRI, "Cầm lấy. Thanh kiếm này có một thanh song sinh - cha cháu mang thanh còn lại theo.",
                   "Take it. This sword has a twin - your father carried the other one."),
        L(NA, "Lưỡi kiếm lóe sáng trong tay bạn, như thể nó đã chờ đợi từ rất lâu.",
              "The blade gleams in your hand, as if it had been waiting a very long time.") },
      { L(CH_EITRI, "Chưa được. Cháu nóng vội quá, giống hệt nó.",
                   "Not yet. You're too hasty - just like him."),
        L(NA, "Mẹo: trước mỗi nước, nhìn xem đối thủ đang chuẩn bị hàng 3 hay hàng 4 ở đâu.",
              "Tip: before each move, check where your opponent is building a three or a four.") } },

    { 0, { "Cô pháp sư bỏ trốn", "The runaway mage" }, CH_MERLIN, AI_EASY, TIME_15_MIN, 1,
      { L(NA, "Bạn rời làng. Ở bìa rừng, một cô gái mặc áo choàng xanh đang bị lính tháp pháp sư truy đuổi.",
              "You leave the village. At the forest's edge, a girl in a blue cloak is being chased by mage tower guards."),
        L(CH_MERLIN, "Tránh ra! Đừng để chúng bắt được ta!",
                  "Out of the way! Don't let them catch me!"),
        L(NA, "Đám lính lạc mất cô trong sương. Cô gái thở dốc, chĩa cây trượng về phía bạn.",
              "The guards lose her in the mist. Panting, the girl points her staff at you."),
        L(CH_MERLIN, "Ngươi là ai? Người của tháp pháp sư sao?",
                  "Who are you? Do you work for the mage tower?"),
        L(CH_YOU, "Tôi đi cứu công chúa. Còn cô là ai mà bị truy đuổi?",
                  "I'm going to rescue the princess. Who are you, and why are they after you?"),
        L(CH_MERLIN, "Ta là Merlin, pháp sư tập sự. Ta biết một bí mật... nhưng chỉ nói với người thắng được ta.",
                  "I'm Merlin, an apprentice mage. I know a secret... but I'll only tell someone who can beat me.") },
      { L(CH_MERLIN, "Ngươi giỏi hơn ta tưởng. Nghe này: con rồng không tự đến. Có kẻ đã triệu hồi nó.",
                  "You're better than I thought. Listen: the dragon didn't come by itself. Someone summoned it."),
        L(CH_MERLIN, "Ta thấy vòng triệu hồi trong tháp, nhưng chưa kịp nhìn mặt kẻ đó. Ta đi cùng ngươi - ta cần biết sự thật.",
                  "I saw the summoning circle in the tower, but not who made it. I'm coming with you - I need the truth."),
        L(NA, "Merlin gia nhập hành trình. Phía sau, ngọn tháp pháp sư lặng lẽ tỏa khói đen.",
              "Merlin joins your journey. Behind you, the mage tower quietly breathes black smoke.") },
      { L(CH_MERLIN, "Không đủ. Một kẻ như ngươi mà đòi đến Hắc Long Sơn sao?",
                  "Not enough. Someone like you, reach Dragon Peak?"),
        L(NA, "Mẹo: hàng 3 hai đầu còn trống nguy hiểm hơn hàng 4 đã bị chặn một đầu.",
              "Tip: an open three is more dangerous than a four already blocked at one end.") } },

    { 0, { "Bóng đen ở cổng làng", "Shadow at the gate" }, CH_KNIGHT, AI_MEDIUM, TIME_15_MIN, 1,
      { L(NA, "Đêm thứ năm. Trên con đường rời quê nhà, một kỵ sĩ giáp đen đứng chắn giữa lối.",
              "Night five. On the road out of your homeland, a knight in black armor blocks the way."),
        L(CH_KNIGHT, "Quay về đi, nhóc. Hắc Long Sơn không dành cho trẻ con.",
                     "Turn back, kid. Dragon Peak is no place for children."),
        L(CH_MERLIN, "Cẩn thận! Giáp của hắn nồng nặc mùi ma thuật hắc ám.",
                  "Careful! His armor reeks of dark magic."),
        L(CH_YOU, "Tôi không quay về. Công chúa đang chờ.",
                  "I'm not turning back. The princess is waiting."),
        L(CH_KNIGHT, "...Vậy thì chứng minh đi.",
                     "...Then prove it.") },
      { L(CH_KNIGHT, "Khá lắm. Nhưng nhớ lấy: ta đã nương tay.",
                     "Not bad. But remember: I held back."),
        L(NA, "Hắn quay ngựa biến vào màn đêm. Trên mặt đất, một huy hiệu bạc rơi lại.",
              "He turns his horse and vanishes into the night. A silver crest lies on the ground."),
        L(NA, "Bạn nhặt lên và chết lặng. Đó là huy hiệu của gia tộc bạn - huy hiệu của cha.",
              "You pick it up and freeze. It's your family crest - your father's crest.") },
      { L(CH_KNIGHT, "Thấy chưa? Về nhà đi.",
                     "See? Go home."),
        L(NA, "Mẹo: hắn chặn rất kỹ. Hãy dựng hai hướng tấn công cùng lúc để hắn không chặn kịp.",
              "Tip: he blocks carefully. Build two lines of attack at once so he can't stop both.") } },

    /* ================= Phan 2 - Rung Suong Mu ================= */
    { 1, { "Lão ẩn sĩ", "The hermit" }, CH_HERMIT, AI_MEDIUM, TIME_10_MIN, 1,
      { L(NA, "Rừng Sương Mù. Cây cối cao vút, sương dày đến mức không thấy bàn tay mình.",
              "The Misty Forest. The trees tower high and the fog is so thick you can't see your own hand."),
        L(NA, "Một túp lều nhỏ hiện ra. Ông lão râu bạc ngồi bên bàn cờ gỗ, như thể đã chờ sẵn.",
              "A small hut appears. A white-bearded old man sits at a wooden board, as if expecting you."),
        L(CH_HERMIT, "Huy hiệu đó... Ngươi là con của Sung. Ta và cha ngươi từng cùng chiến đấu.",
                    "That crest... You're Sung's child. Your father and I once fought side by side."),
        L(CH_HERMIT, "Nghe kỹ: khi trăng máu tròn vào đêm thứ hai mươi, linh hồn công chúa sẽ bị dùng để phong ấn rồng mãi mãi.",
                    "Listen well: when the blood moon is full on the twentieth night, the princess's soul will seal the dragon forever."),
        L(CH_YOU, "Vậy là chỉ còn mười lăm đêm...",
                  "So only fifteen nights left..."),
        L(CH_HERMIT, "Muốn đến kịp, phải học Nước Đôi: một nước tạo hai mối đe dọa. Ngồi xuống bàn cờ gỗ sồi cổ này của ta đi - đánh một ván, ta sẽ dạy.",
                    "To make it in time, learn the Double Threat: one move, two dangers. Sit at my ancient oak board - play me and I'll teach you."),
        L(CH_YOU, "Từ làng ra đây tôi toàn vạch cờ xuống đất... xin tiền bối chỉ giáo trên bàn gỗ này!",
                  "Back home I only scratched boards in the dirt... please teach me on this oak board!") },
      { L(CH_HERMIT, "Tốt! Một nước mở hai đường thắng - đối thủ chỉ chặn được một.",
                    "Good! One move, two winning lines - your opponent can only block one."),
        L(CH_HERMIT, "Vào Rừng Sương Mù đất ẩm ướt không vạch cờ được đâu. Ta tặng ngươi bàn cờ gỗ sồi cổ này - cứ mang theo bên mình mà chiến đấu!",
                    "The Misty Forest ground is too damp to scratch boards. Take this ancient oak board as my gift - carry it and fight on!"),
        L(NA, "Bạn cúi đầu cảm tạ, cẩn thận mang theo bàn cờ gỗ sồi cổ của lão ẩn sĩ - suốt phần còn lại của Rừng Sương Mù, bạn sẽ dùng nó để chiến đấu.",
              "You bow in thanks and take the hermit's ancient oak board - you will carry and play on it through the rest of the Misty Forest."),
        L(CH_HERMIT, "Còn một điều: cha ngươi chưa chết. Ta cảm nhận được hắn... nhưng hắn không còn là chính mình.",
                    "One more thing: your father isn't dead. I can feel him... but he is no longer himself."),
        L(NA, "Bạn nhìn chiếc huy hiệu bạc. Kỵ sĩ áo đen... lẽ nào?",
              "You stare at the silver crest. The Black Knight... could it be?") },
      { L(CH_HERMIT, "Vội vàng thì mất cả rừng. Ngồi xuống, thử lại.",
                    "Haste loses the whole forest. Sit, try again."),
        L(NA, "Mẹo: tìm ô mà đặt vào sẽ tạo cùng lúc hai hàng 3 mở, hoặc một hàng 4 và một hàng 3.",
              "Tip: look for a square that makes two open threes at once, or a four plus a three.") } },

    { 1, { "Băng cướp của Igneel", "Igneel's bandits" }, CH_IGNEEL, AI_MEDIUM, TIME_10_MIN, 1,
      { L(NA, "Đêm thứ bảy. Tiếng huýt sáo vang khắp rừng - bạn và Merlin bị bao vây.",
              "Night seven. Whistles echo through the woods - you and Merlin are surrounded."),
        L(CH_IGNEEL, "Ha! Khách lạ vào rừng của Igneel mà không nộp lộ phí à?",
                    "Ha! Strangers in Igneel's forest without paying the toll?"),
        L(NA, "Trong chớp mắt, bọn cướp trói Merlin lại và kéo cô ra sau đống lửa trại.",
              "In a blink, the bandits tie Merlin up and drag her behind the campfire."),
        L(CH_MERLIN, "Đừng lo cho ta! Đi tiếp đi!",
                  "Don't worry about me! Keep going!"),
        L(CH_YOU, "Không đời nào. Thả cô ấy ra!",
                  "No way. Let her go!"),
        L(CH_IGNEEL, "Luật của rừng này: thắng ta một ván thì lấy người. Thua thì để lại cả kiếm lẫn mạng!",
                    "Law of this forest: beat me and she's yours. Lose, and leave your sword - and your life!") },
      { L(CH_IGNEEL, "Cái gì?! Chưa ai thắng nổi Igneel trong rừng này!",
                    "What?! No one has ever beaten Igneel in this forest!"),
        L(CH_IGNEEL, "...Luật là luật. Thả nó ra. Mà cẩn thận - mấy hôm nay lính tháp pháp sư lùng sục khắp rừng.",
                    "...A deal's a deal. Let her go. And careful - mage tower soldiers have been combing this forest for days."),
        L(CH_MERLIN, "Lính của tháp... chúng vẫn đang tìm ta. Ta đã thấy thứ mà ta không được phép thấy.",
                  "Tower soldiers... they're still hunting me. I saw something I wasn't supposed to see.") },
      { L(CH_IGNEEL, "Kiếm đẹp đấy. Nhưng ta cho ngươi thêm một cơ hội - ta thích kẻ gan dạ.",
                    "Nice sword. But I'll give you another chance - I like brave fools."),
        L(NA, "Mẹo: Igneel đánh liều, tấn công liên tục. Chặn sớm hàng 3 của hắn rồi chờ hắn hở sườn.",
              "Tip: Igneel is reckless and attacks nonstop. Block his threes early and wait for an opening.") } },

    { 1, { "Tiên nữ hồ sương", "Fairy of the misty lake" }, CH_FAIRY, AI_MEDIUM, TIME_10_MIN, 1,
      { L(NA, "Sâu trong rừng là hồ nước phẳng lặng như gương. Ánh sáng bạc lấp lánh trên mặt nước.",
              "Deep in the forest lies a lake as still as a mirror. Silver light shimmers on the water."),
        L(CH_FAIRY, "Lâu lắm rồi mới có người phàm đến hồ Sương. Các ngươi tìm gì?",
                  "It's been ages since a mortal reached the Mist Lake. What do you seek?"),
        L(CH_YOU, "Đường đến Hắc Long Sơn, và sự thật về kẻ đã triệu hồi rồng.",
                  "The way to Dragon Peak, and the truth about who summoned the dragon."),
        L(CH_FAIRY, "Sự thật nặng nề lắm. Thắng ta một ván, mặt hồ sẽ cho các ngươi thấy.",
                  "The truth is heavy. Win a game against me, and the lake will show you.") },
      { L(NA, "Mặt hồ gợn sóng. Hiện lên hình ảnh công chúa bị nhốt trong lồng pha lê đen.",
              "The lake ripples. An image appears: the princess trapped in a black crystal cage."),
        L(CH_PRINCESS, "Có ai nghe thấy không... Đừng đến đây... đây là cái bẫy...",
                       "Can anyone hear me... Don't come here... it's a trap..."),
        L(CH_FAIRY, "Cạnh lồng có bóng người mặc áo choàng thêu huy hiệu hoàng gia. Kẻ thù của các ngươi ở ngay trong cung điện.",
                  "Beside the cage stands a figure in a robe with the royal crest. Your enemy is inside the palace.") },
      { L(CH_FAIRY, "Mặt hồ vẫn còn mờ. Lòng ngươi chưa đủ tĩnh.",
                  "The lake is still clouded. Your mind isn't calm enough."),
        L(NA, "Mẹo: Tiên nữ thích bẫy chéo. Để ý các đường chéo, nhất là quanh quân của cô ấy.",
              "Tip: The Fairy loves diagonal traps. Watch the diagonals, especially around her stones.") } },

    { 1, { "Sói bạc", "The silver wolf" }, CH_LANG, AI_MEDIUM, TIME_10_MIN, 1,
      { L(NA, "Đêm thứ chín. Trăng đỏ hơn. Một tiếng hú dài vang lên, rồi đôi mắt xanh lóe sáng trong bụi rậm.",
              "Night nine. The moon is redder. A long howl rises, then blue eyes flash in the brush."),
        L(CH_LANG, "Grừừ... Đi... khỏi đây... trước khi... ta không giữ được mình...",
                   "Grrr... Leave... before... I lose control..."),
        L(CH_MERLIN, "Hắn bị nguyền! Nhìn vết ấn đen trên cổ hắn - đó là ấn của tháp pháp sư!",
                  "He's cursed! Look at the black mark on his neck - it's the mage tower's seal!"),
        L(CH_YOU, "Có cách nào giải không?",
                  "Is there a way to break it?"),
        L(CH_MERLIN, "Lời nguyền yếu đi khi kẻ bị nguyền thua một Ấn Ngũ Tinh. Ngươi phải thắng hắn!",
                  "The curse weakens when its victim loses to a Five-Star Seal. You have to beat him!") },
      { L(NA, "Bộ lông bạc rụng dần. Trước mặt bạn là một chàng trai mặc giáp trinh sát hoàng gia.",
              "The silver fur falls away. Before you stands a young man in a royal scout's armor."),
        L(CH_LANG_MAN, "Cảm ơn... Ta là Lang, trinh sát của nhà vua. Ta bị nguyền vì đã cướp được lá thư này.",
                   "Thank you... I'm Lang, the king's scout. I was cursed for stealing this letter."),
        L(NA, "Lá thư ra lệnh mở cổng Hắc Long Sơn. Con dấu bên dưới là ấn của Đại pháp sư hoàng gia.",
              "The letter orders the gate of Dragon Peak opened. The seal at the bottom is the Royal Archmage's.") },
      { L(CH_LANG, "Grừừ... CHẠY... ĐI!",
                   "Grrr... RUN!"),
        L(NA, "Mẹo: Lang đánh như thú săn, dồn ép liên tục. Giữ bình tĩnh, chặn đúng chỗ rồi phản đòn.",
              "Tip: Lang hunts like a beast, pressing hard. Stay calm, block the right spot, then strike back.") } },

    { 1, { "Kỵ sĩ áo đen tái xuất", "The Black Knight returns" }, CH_KNIGHT, AI_MEDIUM, TIME_10_MIN, 0,
      { L(NA, "Đêm thứ mười. Ở cửa rừng, bóng giáp đen lại hiện ra giữa màn sương.",
              "Night ten. At the forest's edge, the black armor appears in the mist once more."),
        L(CH_KNIGHT, "Ta đã bảo ngươi quay về. Sao còn cứng đầu?",
                     "I told you to turn back. Why are you so stubborn?"),
        L(CH_YOU, "Huy hiệu này là của cha tôi. Ông lấy nó ở đâu?",
                  "This crest belongs to my father. Where did you get it?"),
        L(CH_KNIGHT, "...Đừng hỏi điều ngươi không muốn biết.",
                     "...Don't ask what you don't want to know."),
        L(NA, "Hắn rút kiếm. Bạn sững người - thanh kiếm ấy giống hệt kiếm của bạn, như hai giọt nước.",
              "He draws his sword. You freeze - it's identical to yours, like two drops of water."),
        L(CH_KNIGHT, "Lần này ta không nương tay đâu.",
                     "This time I won't hold back.") },
      { L(NA, "Đòn cuối làm mũ giáp của hắn nứt toác. Qua khe nứt, bạn thoáng thấy một đôi mắt... buồn đến lạ.",
              "Your final move cracks his helmet. Through the gap, you glimpse a pair of eyes... strangely sad."),
        L(CH_KNIGHT, "Đừng đến Hắc Long Sơn. Làm ơn... con...",
                     "Don't go to Dragon Peak. Please... my child..."),
        L(NA, "Hắn ôm ngực, giật lùi rồi biến mất. Chữ \"con\" vang mãi trong đầu bạn.",
              "He clutches his chest, staggers back and vanishes. The words \"my child\" echo in your mind.") },
      { L(CH_KNIGHT, "Yếu đuối. Thế này thì cứu được ai?",
                     "Weak. Who could you possibly save like this?"),
        L(NA, "Mẹo: đừng để hắn có hàng 4 bị chặn một đầu cộng thêm hàng 3 mở - đó là đòn kết liễu của hắn.",
              "Tip: don't let him combine a blocked four with an open three - that's his finishing blow.") } },

    /* ================= Phan 3 - Vuong Do ================= */
    { 2, { "Cổng thành phong tỏa", "The sealed gate" }, CH_ARTHUR, AI_MEDIUM, TIME_10_MIN, 0,
      { L(NA, "Vương Đô hiện ra sau dãy đồi. Cổng thành đóng chặt, lính canh đứng kín trên tường.",
              "The Royal Capital rises beyond the hills. The gates are sealed and the walls crawl with guards."),
        L(CH_ARTHUR, "Đứng lại! Theo lệnh Đại pháp sư, không người lạ nào được vào thành!",
                    "Halt! By the Archmage's order, no strangers may enter the city!"),
        L(CH_LANG_MAN, "Đội trưởng Arthur! Là tôi, Lang đây. Tôi có bằng chứng về kẻ đứng sau vụ bắt cóc!",
                   "Captain Arthur! It's me, Lang. I have proof of who's behind the kidnapping!"),
        L(CH_ARTHUR, "Lang? Mọi người tưởng cậu chết rồi... Nhưng lệnh là lệnh.",
                    "Lang? Everyone thought you were dead... But orders are orders."),
        L(CH_ARTHUR, "Theo luật cổ, ai thắng đội trưởng gác cổng một ván cờ thì được vào thành. Ngươi dám chứ?",
                    "By ancient law, whoever beats the gate captain at caro may enter. Do you dare?") },
      { L(CH_ARTHUR, "Đúng là khí chất của Sung. Mở cổng!",
                    "That's Sung's spirit all right. Open the gates!"),
        L(CH_ARTHUR, "Nhưng cẩn thận. Từ đêm công chúa mất tích, nhà vua không rời phòng. Chỉ Đại pháp sư được gặp ngài.",
                    "But be careful. Since the princess vanished, the king hasn't left his chambers. Only the Archmage sees him.") },
      { L(CH_ARTHUR, "Luật là luật. Mai quay lại.",
                    "Law is law. Come back tomorrow."),
        L(NA, "Mẹo: Arthur phòng thủ chắc chắn. Kiên nhẫn dựng thế ở giữa bàn rồi mới tấn công.",
              "Tip: Arthur defends solidly. Patiently build in the center before you attack.") } },

    { 2, { "Cung thủ nổi loạn", "The rebel archer" }, CH_RONIN, AI_MEDIUM, TIME_10_MIN, 0,
      { L(NA, "Đêm thứ mười hai. Trong con hẻm tối, một mũi tên cắm phập xuống ngay trước chân bạn.",
              "Night twelve. In a dark alley, an arrow thuds into the ground right at your feet."),
        L(CH_RONIN, "Người lạ vào thành, lại đi cùng trinh sát mất tích và một pháp sư bỏ trốn. Đáng ngờ quá.",
                   "Strangers, traveling with a missing scout and a runaway mage. Very suspicious."),
        L(CH_MERLIN, "Ngươi là quân kháng chiến? Ta nghe nói có nhóm cung thủ chống lại Đại pháp sư.",
                  "You're with the resistance? I heard some archers were standing against the Archmage."),
        L(CH_RONIN, "Có thể. Nhưng ta chỉ tin kẻ có thực lực. Thắng ta, ta sẽ nói những gì ta biết.",
                   "Maybe. But I only trust the capable. Beat me, and I'll tell you what I know.") },
      { L(CH_RONIN, "Được. Ta tin các ngươi.",
                   "Fine. I trust you."),
        L(CH_RONIN, "Mười năm trước, chính Đại pháp sư Yami dẫn đoàn hiệp sĩ của cha ngươi lên núi. Chỉ mình hắn trở về.",
                   "Ten years ago, Archmage Yami led your father's knights up the mountain. Only he came back."),
        L(NA, "Tim bạn đập mạnh. Mọi mảnh ghép đang dần khớp lại.",
              "Your heart pounds. The pieces are starting to fit.") },
      { L(CH_RONIN, "Chậm quá. Trên chiến trường, ngươi đã trúng mười mũi tên rồi.",
                   "Too slow. On a battlefield you'd have taken ten arrows."),
        L(NA, "Mẹo: Ronin rải quân cách quãng rồi mới nối lại. Để ý những quân cách nhau một ô.",
              "Tip: Ronin scatters stones with gaps, then links them. Watch for stones one square apart.") } },

    { 2, { "Đại hội tuyển hiệp sĩ", "The knights' trial" }, CH_FLASHY, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Muốn gặp nhà vua, bạn phải thắng Đại hội tuyển hiệp sĩ - hôm nay đội giải cứu công chúa sẽ được chọn.",
              "To see the king, you must win the Knights' Trial - today the princess's rescue team will be chosen."),
        L(CH_FLASHY, "Hừ, nhà quê cũng đòi làm hiệp sĩ? Ta là Flashy, chưa ai trụ nổi ba mươi nước trước ta!",
                  "Hmph, a farm kid wants to be a knight? I'm Flashy - no one lasts thirty moves against me!"),
        L(CH_YOU, "Vậy thì hôm nay sẽ có người đầu tiên.",
                  "Then today you'll meet the first."),
        L(NA, "Khán đài vỡ òa. Ở hàng ghế danh dự, một người mặc áo choàng tím lặng lẽ quan sát bạn.",
              "The stands erupt. In the seat of honor, a man in a purple robe quietly watches you."),
        L(CH_MERLIN, "...Đó là Đại pháp sư Yami. Thầy của ta.",
                  "...That's Archmage Yami. My master.") },
      { L(CH_FLASHY, "Không thể nào... Ta thua thật sao?",
                  "Impossible... I really lost?"),
        L(CH_FLASHY, "Hừ. Được rồi, ngươi xứng đáng. Khi lên núi nhớ cho ta theo - ta còn nợ ngươi một trận phục thù!",
                  "Hmph. Fine, you've earned it. Take me along to the mountain - I still owe you a rematch!") },
      { L(CH_FLASHY, "Hahaha! Đúng như ta nói, chưa tới ba mươi nước!",
                  "Hahaha! Just as I said, under thirty moves!"),
        L(NA, "Mẹo: Flashy đánh cực nhanh nhưng ít phòng thủ. Trụ qua đợt tấn công đầu rồi phản công ngay.",
              "Tip: Flashy plays fast but rarely defends. Survive his opening rush, then counter at once.") } },

    { 2, { "Quán quân nhà vua", "The king's champion" }, CH_ESCANOR, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Trận chung kết. Đối thủ là quán quân hoàng gia, gã khổng lồ phương Bắc chưa từng để lọt một đường năm.",
              "The final. Your opponent is the royal champion, a northern giant who has never let a line of five through."),
        L(CH_ESCANOR, "Ta là Escanor. Người ta gọi ta là \"Bức tường\". Không gì vượt qua được ta.",
                   "I am Escanor. They call me \"The Wall\". Nothing gets past me."),
        L(CH_YOU, "Bức tường nào cũng có kẽ hở.",
                  "Every wall has a crack."),
        L(CH_ESCANOR, "Ha! Có gan. Nhưng thắng ta rồi ngươi định làm gì?",
                   "Ha! Bold. But if you beat me, then what?"),
        L(CH_YOU, "Gặp nhà vua. Và vạch mặt kẻ phản bội.",
                  "See the king. And unmask a traitor.") },
      { L(CH_ESCANOR, "Bức tường... đã đổ. Ngươi là người đầu tiên.",
                   "The wall... has fallen. You're the first."),
        L(CH_ESCANOR, "Ta không biết kẻ phản bội là ai, nhưng nếu ngươi cần một tấm khiên, Escanor sẽ đứng sau ngươi.",
                   "I don't know who the traitor is, but if you need a shield, Escanor stands behind you."),
        L(NA, "Tiếng kèn vang lên. Nhà vua cho triệu kiến người chiến thắng.",
              "Trumpets sound. The king summons the victor.") },
      { L(CH_ESCANOR, "Bức tường vẫn đứng. Thử lại đi, nhóc.",
                   "The wall still stands. Try again, little one."),
        L(NA, "Mẹo: Escanor chặn rất giỏi. Rải nhiều hàng 2 khắp nơi rồi biến chúng thành nước đôi.",
              "Tip: Escanor blocks superbly. Scatter several twos, then turn them into a double threat.") } },

    { 2, { "Mặt nạ Đại pháp sư", "The archmage's mask" }, CH_YAMI, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Điện Rồng. Nhà vua ngồi trên ngai, gương mặt xanh xao, ánh mắt vô hồn.",
              "The Dragon Hall. The king sits on his throne, pale-faced, his eyes empty."),
        L(CH_KING, "Ngươi... là người chiến thắng? Đại pháp sư nói ngươi là gián điệp của rồng...",
                   "You... are the victor? The Archmage says you're a spy for the dragon..."),
        L(CH_YAMI, "Bệ hạ, kẻ này đi cùng một pháp sư phản bội và một tên lính bị nguyền. Thần xin tự tay thử hắn.",
                   "Majesty, this one travels with a traitor mage and a cursed soldier. Allow me to test him myself."),
        L(CH_MERLIN, "Thầy Yami... con đã thấy thầy vẽ vòng triệu hồi đêm đó.",
                  "Master Yami... I saw you draw the summoning circle that night."),
        L(CH_YAMI, "Con bé lắm lời. Nào tân binh, thắng ta trước mặt nhà vua đi - nếu ngươi làm được.",
                   "Such a chatterbox. Come, recruit - beat me before the king, if you can.") },
      { L(NA, "Bạn đặt quân cuối. Lang giơ cao lá thư mang ấn Đại pháp sư. Cả điện ồ lên.",
              "You place the final stone. Lang raises the letter bearing the Archmage's seal. The hall gasps."),
        L(CH_YAMI, "Lũ ngu! Công chúa mang trong mình Ấn Ngũ Tinh cổ - có nó, ta sẽ điều khiển cả Hỏa Long!",
                   "Fools! The princess carries the ancient Five-Star Seal - with it, I will command the Fire Dragon!"),
        L(NA, "Yami vung trượng. Nhà vua hóa đá. Một luồng khói đen cuốn lấy Merlin rồi bay thẳng về Hắc Long Sơn.",
              "Yami swings his staff. The king turns to stone. Black smoke seizes Merlin and flies straight to Dragon Peak.") },
      { L(CH_YAMI, "Thấy chưa, bệ hạ? Chỉ là một đứa trẻ hoang tưởng.",
                   "You see, Majesty? Just a deluded child."),
        L(NA, "Mẹo: Yami gài bẫy nhiều tầng. Trước khi tấn công, xem hắn đã có sẵn nước đôi nào chưa.",
              "Tip: Yami sets layered traps. Before attacking, check whether he already has a double threat waiting.") } },

    /* ================= Phan 4 - Hac Long Son ================= */
    { 3, { "Cầu đá trăng máu", "Bridge of the blood moon" }, CH_KENJI, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Hắc Long Sơn. Trăng máu đã gần tròn. Lối lên đỉnh chỉ có một cây cầu đá vắt qua vực lửa.",
              "Dragon Peak. The blood moon is nearly full. The only way up is a stone bridge over a chasm of fire."),
        L(CH_KENJI, "Dừng lại. Ta là Kenji, đến từ phương Đông. Con rồng này đã thiêu rụi làng ta. Đầu nó là của ta.",
                    "Stop. I am Kenji, from the East. This dragon burned my village. Its head is mine."),
        L(CH_YOU, "Tôi đến để cứu người, không phải để giết rồng.",
                  "I came to save people, not to slay a dragon."),
        L(CH_KENJI, "Vậy thì phải qua được ta. Trên cây cầu này, chỉ kẻ mạnh hơn mới được đi tiếp.",
                    "Then you must get past me. On this bridge, only the stronger one goes on."),
        L(NA, "Giữa cầu là một bàn cờ đá cổ phủ tro núi lửa. Bên cạnh là hai túi đá đen và trắng, thô ráp như vừa nhặt dưới vực.",
              "An ancient stone board lies on the bridge, dusted with volcanic ash. Beside it sit bags of rough black and white stones.") },
      { L(CH_KENJI, "Ngươi đánh như một kiếm sĩ thực thụ. Ta sai rồi... cứu người khó hơn giết rồng nhiều.",
                    "You play like a true swordsman. I was wrong... saving people is far harder than slaying dragons."),
        L(CH_KENJI, "Đi đi. Ta sẽ giữ cầu, không để quân của Yami đuổi theo các ngươi.",
                    "Go. I'll hold the bridge so Yami's soldiers can't follow you.") },
      { L(CH_KENJI, "Kiếm của ngươi còn chậm. Đứng dậy, thử lại.",
                    "Your blade is still slow. Get up and try again."),
        L(NA, "Mẹo: Kenji ra đòn nhanh như kiếm. Chặn sớm các hàng 3 mở của anh ta rồi mới phản công.",
              "Tip: Kenji strikes as fast as a blade. Block his open threes early, then counter.") } },

    { 3, { "Người bạn bị điều khiển", "A friend enthralled" }, CH_MERLIN_DARK, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Trong đại sảnh lâu đài, Merlin đứng bất động giữa vòng tròn ma thuật, đôi mắt rực tím.",
              "In the castle hall, Merlin stands motionless in a magic circle, her eyes glowing purple."),
        L(CH_YOU, "Merlin! Là tôi đây!",
                  "Merlin! It's me!"),
        L(CH_MERLIN_DARK, "Ta... không biết ngươi. Chủ nhân ra lệnh... tiêu diệt kẻ xâm nhập.",
                  "I... don't know you. The master commands... destroy the intruder."),
        L(CH_YAMI, "Để xem ngươi có dám đánh bại chính bạn mình không, tân binh.",
                   "Let's see if you dare defeat your own friend, recruit."),
        L(CH_YOU, "Tôi sẽ thắng, Merlin. Để đưa cậu trở về.",
                  "I'll win, Merlin. To bring you back.") },
      { L(NA, "Vòng tròn ma thuật vỡ tan. Merlin ngã khuỵu, ánh tím trong mắt cô tắt dần.",
              "The magic circle shatters. Merlin collapses as the purple light fades from her eyes."),
        L(CH_MERLIN, "Ngươi... vẫn đến cứu ta. Đồ ngốc...",
                  "You... still came for me. You idiot..."),
        L(CH_MERLIN, "Nghe này, công chúa bị giam ở tháp cao nhất. Nhưng có người canh... người mà ngươi không muốn đối mặt.",
                  "Listen, the princess is held in the highest tower. But someone guards it... someone you won't want to face.") },
      { L(CH_MERLIN_DARK, "Kẻ yếu... không xứng... làm bạn...",
                  "The weak... don't deserve... friends..."),
        L(NA, "Mẹo: Merlin vẫn đánh như trước - thích hàng 3 có khoảng trống ở giữa. Chặn vào khoảng trống.",
              "Tip: Merlin still plays as before - she loves threes with a gap. Block the gap.") } },

    { 3, { "Gỡ mặt nạ", "Unmasked" }, CH_KNIGHT, AI_HARD, TIME_10_MIN, 0,
      { L(NA, "Đêm thứ mười tám. Trước cửa tháp cao nhất, Kỵ sĩ áo đen đứng chờ, mũi kiếm cắm xuống đất.",
              "Night eighteen. Before the highest tower, the Black Knight waits, sword point in the ground."),
        L(CH_KNIGHT, "Ta đã cầu xin ngươi đừng đến.",
                     "I begged you not to come."),
        L(CH_YOU, "Tôi biết ông là ai. Bỏ mặt nạ xuống đi... cha.",
                  "I know who you are. Take off the mask... father."),
        L(CH_KNIGHT, "...Lời nguyền của Yami trói buộc ta. Nếu con thua, ta sẽ buộc phải giết con.",
                     "...Yami's curse binds me. If you lose, I will be forced to kill you."),
        L(CH_KNIGHT, "Vậy nên hãy thắng. Đánh bằng tất cả những gì cha chưa kịp dạy con.",
                     "So win. Fight with everything I never got to teach you.") },
      { L(NA, "Chiếc mũ giáp đen rơi xuống, vỡ thành tro. Gương mặt hiện ra - gầy gò, hốc hác, nhưng đôi mắt đầy yêu thương.",
              "The black helmet falls and crumbles to ash. A face appears - gaunt and worn, but with eyes full of love."),
        L(CH_SUNG, "Con lớn thật rồi... Mười năm trước, Yami dùng pha lê đen biến Hỏa Long thành nô lệ. Rồng chưa bao giờ là kẻ ác.",
                    "You've grown so much... Ten years ago, Yami used a black crystal to enslave the Fire Dragon. It was never evil."),
        L(CH_SUNG, "Yami đang thả Hỏa Long trấn giữ sân tháp. Hãy giải thoát cho rồng trước - rồi hai cha con ta cùng lên đỉnh đối đầu Yami!",
                    "Yami set the Fire Dragon to guard the tower court. Free the dragon first - then we'll climb to the summit and face Yami!") },
      { L(CH_KNIGHT, "Không... đứng dậy đi con! Đừng bắt cha phải làm điều đó!",
                     "No... get up, child! Don't make me do this!"),
        L(NA, "Mẹo: cha bạn đánh bài bản như sách. Hãy đi những nước lạ để phá thế của ông.",
              "Tip: your father plays by the book. Use unusual moves to break his patterns.") } },

    { 3, { "Hỏa Long thức tỉnh", "The dragon awakens" }, CH_DRAGON, AI_HARD, TIME_5_MIN, 0,
      { L(NA, "Đêm thứ mười chín. Trước bậc thang lên đỉnh tháp, Hỏa Long sà xuống gầm vang, xiềng xích pha lê đen tỏa khói tím.",
              "Night nineteen. Before the steps to the summit, the Fire Dragon swoops down roaring, black crystal chains smoking purple."),
        L(CH_DRAGON, "GRAAAH! NỖI ĐAU... MƯỜI NĂM XIỀNG XÍCH... TA SẼ THIÊU RỤI TẤT CẢ!",
                     "GRAAAH! THE PAIN... TEN YEARS IN CHAINS... I WILL BURN IT ALL!"),
        L(CH_SUNG, "Rồng là thần hộ vệ của vương quốc! Nó đang bị pha lê đen của Yami hành hạ - cần được xoa dịu, không phải bị giết!",
                    "The dragon guards this kingdom! Yami's black crystal torments it - it must be calmed, not killed!"),
        L(CH_YAMI, "Ha ha ha! Vượt qua con thú cưng của ta trước đi, tân binh! Đỉnh tháp và công chúa đang chờ ta!",
                   "Ha ha ha! Get past my pet first, recruit! The summit and the princess await me!"),
        L(CH_YOU, "Hỏa Long! Nhìn tôi này. Tôi không đến để giết ngươi - tôi đến để phá xiềng xích và giải thoát ngươi!",
                  "Fire Dragon! Look at me. I didn't come to slay you - I came to break your chains and set you free!"),
        L(NA, "Ngọn lửa cuồng nộ rực sáng cả sân tháp. Chỉ một Ấn Ngũ Tinh thuần khiết mới đánh thức được trái tim rồng.",
              "Raging flames light up the tower court. Only a pure Five-Star Seal can awaken the dragon's heart.") },
      { L(NA, "Ấn Ngũ Tinh tỏa sáng rực rỡ. Xiềng xích pha lê đen trên cổ Hỏa Long vỡ tan, ngọn lửa cuồng nộ tắt dần.",
              "The Five-Star Seal blazes bright. The black crystal chains around the Fire Dragon shatter and its wild flames fade."),
        L(CH_DRAGON, "Gầm... Ta nhớ ra rồi... Yami! Kẻ đã giam cầm ta mười năm! Lên lưng ta đi, hiệp sĩ trẻ - ta sẽ đưa ngươi tới chỗ hắn!",
                     "Grrr... I remember now... Yami! He chained me for ten years! Mount my back, young knight - I'll carry you to him!"),
        L(NA, "Hỏa Long đã được giải thoát! Đôi mắt rồng hiền trở lại nhưng rực cháy quyết tâm, tung cánh đưa bạn thẳng lên đỉnh tháp.",
              "The Fire Dragon is free! Its eyes calm yet fierce with resolve, it spreads its wings and flies you straight to the summit.") },
      { L(CH_DRAGON, "LỬA... SẼ NUỐT CHỬNG... TẤT CẢ!",
                     "FIRE... WILL DEVOUR... EVERYTHING!"),
        L(NA, "Mẹo: Hỏa Long tấn công dữ dội từ mọi hướng. Chặn từng đường một - và đừng bao giờ bỏ cuộc.",
              "Tip: the Fire Dragon attacks fiercely from every side. Block one line at a time - and never give up.") } },

    { 3, { "Đại pháp sư hóa quỷ", "The archmage unbound" }, CH_YAMI, AI_HARD, TIME_5_MIN, 0,
      { L(NA, "Đêm thứ hai mươi. Trăng máu tròn vành vạnh trên đỉnh tháp. Công chúa bị giam trong lồng pha lê đen, ánh trăng đỏ chiếu thẳng vào cô.",
              "Night twenty. The blood moon is full atop the tower. The princess is caged in black crystal under its crimson glare."),
        L(CH_YAMI, "Cái gì?! Hỏa Long... ngươi đã thoát khỏi xiềng xích sao?! Không sao - ta không cần ngươi nữa!",
                   "What?! Fire Dragon... you broke free of your chains?! No matter - I don't need you anymore!"),
        L(NA, "Yami điên cuồng nuốt viên pha lê đen gốc. Thân hình hắn vặn vẹo hóa quỷ, ma lực trăng máu bùng lên ngập trời.",
              "Yami madly swallows the core black crystal. His body twists into a demon as blood-moon magic floods the sky."),
        L(CH_YAMI, "Trăng tròn rồi! Sức mạnh của Ấn Ngũ Tinh và cả vương quốc này sẽ thuộc về ta mãi mãi!",
                   "The moon is full! The Five-Star Seal and this entire kingdom will be mine forever!"),
        L(CH_PRINCESS, "Ấn Ngũ Tinh... ta sẽ truyền nó cho ngươi! Hãy cùng Hỏa Long đánh bại hắn!",
                       "The Five-Star Seal... I'll pass it to you! Stand with the Fire Dragon and defeat him!"),
        L(CH_YOU, "Ông đã lừa cả vương quốc và đày đọa Hỏa Long suốt mười năm. Hôm nay mọi chuyện kết thúc, Yami!",
                  "You deceived the whole kingdom and tormented the Fire Dragon for ten years. Today it ends, Yami!"),
        L(NA, "Trận quyết chiến cuối cùng. Hỏa Long gầm vang sát cánh sau lưng bạn, thời gian chỉ còn tính bằng hơi thở.",
              "The final battle. The Fire Dragon roars at your back; time is measured in breaths.") },
      { L(CH_YAMI, "Không... KHÔNG! Ấn Ngũ Tinh... sức mạnh của ta... đang tan biến...",
                   "No... NO! The Five-Star Seal... my power... it's fading away..."),
        L(CH_PRINCESS, "Lồng pha lê vỡ rồi! Ngươi đã đánh bại Yami, cứu ta và giải thoát cả Hỏa Long. Vương quốc này nợ ngươi tất cả, hiệp sĩ.",
                       "The crystal cage shattered! You defeated Yami, saved me and freed the dragon. This kingdom owes you everything, knight."),
        L(NA, "Trăng máu tan đi. Nhà vua tỉnh lại, cha bạn trở về nhà, Hỏa Long lại hộ vệ vương quốc, và bạn được phong hiệp sĩ của Vương quốc Caro.",
              "The blood moon fades. The king awakens, your father returns home, the dragon guards the realm again, and you are knighted in Caro.") },
      { L(CH_YAMI, "Ha ha ha! Trăng máu đã thuộc về ta rồi, tân binh!",
                   "Ha ha ha! The blood moon belongs to me now, recruit!"),
        L(NA, "Mẹo: Yami mạnh nhất khi có thời gian dựng thế. Tấn công sớm, buộc hắn phải chặn liên tục.",
              "Tip: Yami is strongest when given time to build. Attack early and keep him blocking.") } },
};

/* ---------------- phan mo dau (sau khi dat ten): 5 tranh minh hoa ---------------- */
/* Cau thu 4 co %s = ten nhan vat chinh. */
static const StoryText PROLOGUE[STORY_PROLOGUE] = {
    { "Ở Vương quốc Caro, năm ngôi sao thẳng hàng tạo thành Ấn Ngũ Tinh - phép thuật mạnh nhất thế gian. Mọi tranh chấp đều được phân xử trên bàn cờ caro, và công chúa mang trong mình Ấn Ngũ Tinh cổ xưa.",
      "In the Kingdom of Caro, five stars in a row form the Five-Star Seal, the mightiest magic in the world. Every dispute is settled on a caro board, and the princess carries the ancient Seal within her." },
    { "Đêm lễ hội Trăng Rằm, mặt trăng bỗng nhuốm đỏ như máu. Hỏa Long gầm lên xé toạc bầu trời, sà xuống hoàng cung và cắp công chúa bay về phía Hắc Long Sơn.",
      "On the night of the Full Moon Festival, the moon suddenly turned blood red. The Fire Dragon tore through the sky, swooped onto the palace and carried the princess off toward Dragon Peak." },
    { "Công chúa bị nhốt trong lồng pha lê đen trên đỉnh tháp. Khi trăng máu tròn vào đêm thứ hai mươi, linh hồn cô sẽ bị dùng để phong ấn rồng mãi mãi.",
      "The princess is locked in a black crystal cage atop the tower. When the blood moon is full on the twentieth night, her soul will be used to seal the dragon forever." },
    { "Bạn là %s, hiệp sĩ trẻ của làng Khởi Đầu, con của Hiệp sĩ Sung - người đã lên núi đánh rồng mười năm trước và không bao giờ trở về. Trong tay bạn là thanh kiếm của cha.",
      "You are %s, a young knight of Dawn Village, child of Sir Sung - who climbed the mountain to fight the dragon ten years ago and never returned. In your hand is your father's sword." },
    { "Nhiệm vụ: vượt qua 20 thử thách caro qua Làng Khởi Đầu, Rừng Sương Mù, Vương Đô và Hắc Long Sơn, rồi cứu công chúa trước khi trăng máu tròn. Hành trình bắt đầu!",
      "Your mission: win 20 caro trials across Dawn Village, the Misty Forest, the Royal Capital and Dragon Peak, and rescue the princess before the blood moon is full. The journey begins!" },
};

const char *storyPrologue(int k) {
    return (k >= 0 && k < STORY_PROLOGUE) ? storyText(PROLOGUE[k]) : "";
}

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
