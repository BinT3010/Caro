# Do an CARO - Co so lap trinh (C, console Windows)

Viet bang **C thuan (C99)**, mo hinh Model - View - Control, chay tren Windows console.

## Cach bien dich va chay

**Quan trong:** phai chay trong cua so console that (cmd / Windows Terminal / PowerShell), khong chay trong o "Debug Console" cua VS Code.
Chuong trinh can lien ket thu vien `winmm` (am thanh) va `gdi32` (cua so do hoa: sanh cho va che do cot truyen).

`caro.exe` **khong** nam trong repo (da khai bao trong `.gitignore`), moi thanh vien tu bien dich tren may minh.

### VS Code
1. Cai MinGW-w64 (gcc, gdb) va extension *C/C++*.
2. Mo thu muc du an -> `Ctrl+Shift+B` (task "build caro", cau hinh trong `.vscode/tasks.json`) -> mo terminal, go `.\caro.exe`.
   Hoac bam F5 (cau hinh san trong `.vscode/launch.json`: tu build roi mo cua so console rieng).
3. Cach khac: cai extension *CMake Tools*, chon kit va bam Build/Run (da co `CMakeLists.txt`).
4. Khong dung VS Code: chay `build.bat` (MinGW) trong cmd.

### Visual Studio
- **Cach 1 (de nhat):** `File > Open > Folder...` chon thu muc du an (co `CMakeLists.txt`) -> chon target `caro.exe` -> `Ctrl+F5`.
- **Cach 2:** tao *Empty Project* (C++), them tat ca file `.c` / `.h` vao, bam chuot phai du an > Properties >
  *C/C++ > Advanced > Compile As* = **Compile as C Code (/TC)**; thu vien `winmm.lib` da duoc khai bao trong `sound.c`
  (`#pragma comment`). Sau do `Ctrl+F5`.
- **Cach 3:** mo *Developer Command Prompt*, chay `build_msvc.bat`.
- Luu y: khi chay tu Visual Studio, thu muc lam viec la thu muc du an, nen cac file luu van / lich su / cai dat nam o day.

### Tieng Viet co dau
- Mac dinh game la tieng Viet co dau (doi sang English trong Cai dat). Chu duoc in bang `WriteConsoleW` (Unicode) nen khong phu thuoc bang ma
  cua console; neu console dang dung font raster cu, game tu doi sang font **Consolas**.
- File nguon luu dang **UTF-8**. gcc doc UTF-8 san; MSVC can co `/utf-8` (da them vao `build_msvc.bat` va `CMakeLists.txt`).
  Khi sua file trong Visual Studio / VS Code, giu ma hoa UTF-8 (khong doi sang Windows-1258).
- Moi chu in ra man hinh phai qua `printText` / `printAt` trong `view.c` (khong dung `printf`), va can le bang
  `utf8Width` / `utf8Fit` (chu co dau chiem 2-3 byte nhung chi 1 o tren man hinh).
- Go ten co dau: bat Unikey / EVKey, bang ma **Unicode (dung san)**. Ten file luu van van chi dung chu khong dau.

Neu dung Windows Terminal moi (Win 11), viec tu dong doi kich thuoc cua so co the khong co tac dung; hay chay trong `cmd.exe` (conhost) hoac keo to cua so thu cong.

## Cach choi
| Phim | Tac dung |
|---|---|
| W / A / S / D (hoac mui ten) | Di chuyen (o dang chon duoc to nen sang) |
| Enter | Danh X / O (X di truoc) |
| L | Luu van (nhap ten file, luon luu thanh `ten.caro`; khong cho dung ten CON, NUL, COM1...) |
| T | Tai van (nhap ten file; co danh sach file da luu) |
| U | Di lai - **chi khi choi voi may** (xoa nuoc cua may + nuoc cua ban, danh lai) |
| Esc | Thoat ve menu (hoi co luu khong) |

Thang khi co **5 quan lien tiep** (ngang, doc, cheo), 6 quan tro len cung tinh. Ban co day ma khong ai thang -> hoa.
Cuoi van: chon *Choi lai* (Y) hoac *Ve menu* (N/Esc). Diem so cua 2 nguoi duoc giu qua cac van lien tiep.

### Gioi han thoi gian (kieu dong ho co vua)
*New Game* -> chon che do choi -> **dat ten** (2 nguoi: nguoi choi 1 (X) roi nguoi choi 2 (O); choi voi may: chi ten nguoi choi) -> chon **5 phut**, **10 phut** hoac **15 phut** (Quay lai/Esc: chon lai che do).

**Giao dien do hoa cho moi muc cua sanh cho** (`gui_story.c`: guiGameRun) - *Van moi*, *Tai van*, *Lich su dau*, *Cai dat*
deu ve ngay tren cua so sanh cho (console van an), cung phong cach voi cot truyen (canh dem, trang mau, chan dung pixel art):
- **Van moi**: thanh tien trinh o tren (Che do -> Ten -> Thoi gian -> San dau).
  1. **Chon che do** - 4 the: *Nguoi dau nguoi* (2 thanh kiem bat cheo + quan X / O), *Dau may - De* (luyen kiem cung Jin),
     *- Trung binh* (thu tai Doi truong Arthur), *- Kho* (doi mat Hoa Long); moi the co chan dung doi thu va 1-3 vien ngoc do kho,
     canh nen doi theo doi thu (lang / vuong do / nui rong). Lan sau mo lai nho che do vua choi.
  2. **Dat ten** - 2 nguoi: nguoi choi 1 (di truoc) roi nguoi choi 2 (khong cho trung ten, khong phan biet hoa thuong);
     dau may: chi ten cua ban (cam X), hien doi thu "May (De)"... cam O. De trong = ten mac dinh trong Cai dat.
  3. **Thoi gian** - 5 phut (Chop nhoang), 10 phut (Tieu chuan), 15 phut (Thong tha) moi ben.
  4. **San dau** - 1 trong 4 ban co cua 4 phan cot truyen (ban co thu nho xem truoc): Phan 1 nen dat duoi goc soi 15 x 15
     nhu chuong 1 (X / O vach bang que), Phan 2 ban go soi, Phan 3 ban da khac rune, Phan 4 ban da Hac Long (quan da den / trang).

  Thi dau: ben phai 2 khung nguoi choi (quan co - dau may thi la chan dung doi thu -, ten, so nuoc, dong ho), "Luot cua <ten>" /
  "<may> dang suy nghi...", ti so. Nut **Luu van (L)**, **Di lai (U)** (chi khi dau may), **Bo tran (Esc)**; Esc hoi:
  *Danh tiep* / *Luu roi thoat* / *Bo tran*. Het tran: "<ten> THANG!" / HOA, **Dau lai** (giu ti so) hoac **Ve sanh cho**;
  ket qua ghi vao Lich su dau.
- **Luu van** (trong tran): hop nhap ten file (chu khong dau, so, `- _ .`, luon thanh `ten.caro`), danh sach file da luu
  (bam de ghi de), hoi truoc khi ghi de. Van da tai thi goi y san ten cu. File giao dien do hoa: `CARO-SAVE 2`
  (them `size <hang> <cot>` va `arena <0..3>`), ghi ca che do may, ti so, dong ho, thoi gian da choi.
- **Tai van**: danh sach file `.caro` (bieu tuong theo mau san, ten 2 ben, che do; file hong bao do) + **xem truoc** ban co
  that, san, che do, ten 2 ben, luot, ti so, dong ho con lai, chan dung 2 ben. Enter / bam 2 lan = danh tiep dung trang thai
  da luu (dau may: may danh tiep neu toi luot may). Doc duoc ca file console cu `CARO-SAVE 1` (ban 12 x 12 -> ban go soi 12 x 12).
- **Lich su dau**: 4 o thong ke (tong so tran, X thang, O thang, hoa) + bang cac tran (moi nhat o tren): so thu tu, thoi diem,
  nguoi X, nguoi O (nguoi thang co vuong mien), ket qua, so nuoc, thoi gian; cuon bang mui ten / lan chuot / PgUp PgDn,
  thanh cuon; **Xoa lich su (C)** co hop hoi lai.
- **Cai dat**: am thanh (cong tac bat / tat), am luong (10 vach, bam vao vach hoac trai / phai), ten mac dinh nguoi choi 1 / 2
  (Enter hoac bam de sua ngay trong o, go duoc tieng Viet), ngon ngu (Tieng Viet | English, doi ngay ca tieu de cua so),
  toan man hinh (cong tac, nhu F11), nut *Nghe thu*; Esc / *Luu & quay lai* ghi `caro_settings.cfg`.

Moi man: chuot hoac phim (mui ten, Enter, Esc = quay lai buoc truoc / ve sanh cho). Bien moi truong `CARO_CONSOLE_UI=1`
(hoac `CARO_CONSOLE_PVP=1`) giu cac man console cu (Van moi, Tai van, Lich su dau, Cai dat) - dung cho `tests/ui_test.c`.
- Moi ben (nguoi choi hoac may) co **tong** so phut do cho **ca van**. Dong ho cua ben nao chi chay trong
  luot cua ben do, **khong** duoc cong them sau moi nuoc. Ben nao het gio truoc thi **thua**
  (dong thong bao ghi "HET GIO!"), ket qua duoc ghi vao diem va lich su nhu thang/thua binh thuong.
- Ap dung cho ca che do 2 nguoi va choi voi may; dong ho cua may chay ca trong luc may "suy nghi".
- Bang thong so hien "Gio moi ben", thoi gian con lai cua tung ben (ben dang toi luot co dau `<`,
  con duoi 30 giay chuyen mau do) va tong thoi gian van.
- Dong ho tam dung khi luu/tai van (L/T), khi hoi thoat (Esc) va khi van ket thuc.
  Choi lai giu nguyen muc thoi gian, ca 2 ben day gio lai.
- File luu ghi thoi gian con lai cua 2 ben (`clock <gioi han> <ms X> <ms O>`); file cu chua co dong nay
  duoc tai voi 10 phut moi ben.
- Di lai (U) khong tra lai thoi gian da dung.

### Choi voi may
*New Game* -> chon **2 nguoi choi**, **Choi voi may - De**, **- Trung binh** hoac **- Kho**.
Nguoi choi cam **X** (di truoc), may cam **O**. Sau moi nuoc cua nguoi, may "suy nghi" khoang 0,35 giay
(muc Kho doi khi lau hon, toi da khoang 1 giay) roi danh, con tro nhay toi o may vua danh.
Ca 3 muc deu thang ngay neu co the va chan khi nguoi choi sap co 5.
- **De**: phong thu yeu, chon ngau nhien 1 trong 3 o kha nhat -> nguoi moi choi van thang duoc.
- **Trung binh**: luon chon o tot nhat (tan cong + phong thu) nhung chi nhin 1 nuoc, khong tinh truoc.
- **Kho**: tim chuoi "danh 4 lien tuc" (doi thu buoc phai chan) dan toi thang; neu khong co thi
  nhin truoc 4 nuoc (ca 2 ben) bang tim kiem negamax + cat tia alpha-beta.
Do manh (may dau voi may, 20 van, 4 nuoc dau ngau nhien): Trung binh thang De 19/20; Kho thang De 20/20;
Kho gap Trung binh: thang 13, thua 2, hoa 5.
Che do choi duoc ghi vao file luu (`mode 0/1/2/3`) nen tai lai van se tiep tuc dau voi may;
file luu cu (chua co dong `mode`) duoc tai o che do 2 nguoi.
Lich su ghi ten may la `May (De)` / `May (Trung binh)` / `May (Kho)`.

**Di lai (phim U)** - chi co khi choi voi may, che do 2 nguoi bam U se bao "Chi duoc di lai khi choi voi may!".
Moi lan bam U xoa nuoc vua roi cua may **va** nuoc cua ban ngay truoc do, con tro ve dung o ban vua danh
de ban danh lai. Bam nhieu lan de lui nhieu nuoc; khong gioi han so lan, bang thong so hien so lan da dung.
Lich su nuoc di bat dau lai khi sang van moi hoac khi tai van tu file (chi lui duoc cac nuoc danh sau khi tai).

### Cot truyen "Huyet Nguyet" - hanh trinh giai cuu cong chua (fantasy, choi voi may, offline)
Sanh cho -> **Cot truyen** chay **ngay tren cua so sanh cho** (cung 1 cua so, khong mo cua so moi, console van an);
Esc o man chon chuong / nut X thi quay lai sanh cho tren chinh cua so ay.
Cot truyen: Hoa Long bat cong chua ve Hac Long Son; **20 chuong = 20 dem truoc trang mau** (man chon chuong co
dem nguoc "Dem N / 20"). Tan binh (ten nguoi choi dat) di qua Lang Khoi Dau -> Rung Suong Mu -> Vuong Do -> Hac Long Son,
moi chuong la 1 tran caro voi 1 doi thu. Nut that: Ky si ao den chan duong la **cha** bi nguyen; **Dai phap su Yami**
cua trieu dinh la ke trieu hoi rong; **Hoa Long** von la than ho ve bi no le hoa. 22 nhan vat (theo `Huyet_Nguyet_pixel.png`):
Ban (hiep si tre), Jin, Krag, Eitri, Merlin, Ky si ao den (cha ban; bi danh bai, lo mat thanh **Sung**), An si, Igneel, Tien nu, Lang (dang soi),
Doi truong Arthur, Ronin, Flashy, Escanor, Dai phap su Yami, Kenji, Cong chua, Hoa Long, Nha vua, Merlin (bi dieu khien - chuong 17),
Lang (dang nguoi - sau khi giai nguyen o chuong 9), Sung (cha ban, sau khi Ky si ao den bi danh bai o chuong 18).
Choi bang **chuot** hoac **ban phim**. Cua so tu phong to theo do phan giai / ti le man hinh (100%, 125%, 150%...).
- **Man chon chuong**: danh sach 20 chuong (dau tich = da thang, o khoa = chua mo), ben phai la chan dung doi thu,
  kieu ban co, do kho, thoi gian, co duoc di lai khong, 1 cau trich loi thoai va thanh tien trinh.
  Mui ten len/xuong (hoac nhap chuot) chon chuong, trai/phai nhay phan, Enter / nut "Vao chuong", Esc ve sanh cho.
- **Man loi thoai** (kieu visual novel): canh nen theo phan (lang le hoi den long, rung suong co ho va dom dom, vuong do tuong thanh co hieu, Hac Long Son trang mau dung nham),
  nguoi choi ben trai, doi thu ben phai, nguoi dang noi giu mau, nguoi nghe chuyen kieu tranh chi.
  Chu hien dan tung ky tu; Enter / Space / nhap chuot sang cau tiep, Esc hoac nut "Bo qua" toi cau cuoi.
- **Man thi dau**: ban co theo tung phan:
  | Phan | Ban co |
  |---|---|
  | 1 - Lang Khoi Dau | Chuong 1: **nen dat duoi goc soi 15 x 15** (Jin lay que vach luoi xuong dat: ranh toi + mep dat sang, X / O cung vach bang que; soi, co, la soi rung). Chuong 2-5: **Giay da cuu 30 hang x 20 cot**, **ke tay bang muc** (dong ke nghieng, run, day mong khong deu; X va O viet tay: net run, O meo khong khep tron), mep chay sem, vet loang |
  | 2 - Rung Suong Mu | Ban go soi co 15 x 15, **quan da den / trang** |
  | 3 - Vuong Do | **Tam da granite nguyen khoi** 15 x 15 (dac, co do day, mep vat, hat da, vet nut), duong ke **duc thang vao da**, rune duc quanh vien, **quan da den / trang** |
  | 4 - Hac Long Son | **Tam da nui lua nguyen khoi** 15 x 15 (giong Phan 3, mau nau do), duong ke **nguoi vach tay bang phan** (lech, run, thua ra 2 dau, nhieu dong to lai 2 lan), **quan da den / trang**; luat caro thuong (5 quan tro len la thang) |
  Nhap chuot vao o (hoac mui ten + Enter) de danh; o dang tro duoc to sang, nuoc vua danh co cham vang,
  duong thang nhap nhay. Khung ben phai: chan dung + dong ho tung ben (het gio la thua), so nuoc, trang thai
  ("Luot cua ban" / "... dang suy nghi"). May tinh nuoc o luong rieng nen cua so khong bi dung hinh.
  U / nut "Di lai" (chi Phan 1), Esc / nut "Bo tran" (hoi lai; Y = bo, Enter/Esc = danh tiep; bo tran khong tinh ket qua).
- Quan da (Phan 2-4): moi vien meo mo khong deu, mat san sui (cham dom sang / toi), co vet nut, bong do - nhin la biet da tu nhien;
  nguoi choi cam da den, may cam da trang. Cot truyen khong con luat "dung 5 quan" (engine van ho tro, co test rieng).
- Thang thi mo khoa chuong sau; thua hoac hoa thi "Dau lai". Tran cot truyen duoc ghi vao Lich su dau.
- Vao **Cot truyen**, man dau tien la **dat ten tan binh** ngay trong cua so (go duoc tieng Viet co dau, khong goi y ten;
  Enter khi chua go thi nhac "Tan binh can co mot cai ten!"; Esc: giu ten cu).
- Dat ten xong la **phan mo dau**: 5 tranh minh hoa + loi dan truyen hien dan tung chu (Vuong quoc Caro va An Ngu Tinh;
  dem trang mau rong cap cong chua; cong chua trong long pha le den; ban la ai - chan dung hiep si + ten ban dat;
  ban do giay da lo trinh 4 vung = nhiem vu). Enter / nhap chuot / nut "Tiep": tranh sau; Esc / "Bo qua": vao man chon chuong.
  Chan dung la **sprite pixel art toan than** lay tu `assets/nhan-vat.png` (5 cot x 5 hang, moi o 300 x 290 - cat tu the nhan vat trong `Huyet_Nguyet_pixel.png`, giu nguyen diem anh; dung thu tu nhan vat
  trong story.h); khong co file thi ve bang code (pixel hoa chan dung vector). Theo phong cach fantasy: mat vua phai (khong to kieu chibi); phan dien (Krag, Igneel, Dai phap su Yami, Ky si ao den)
  co mat hep xech phat sang, nhech mep lo rang nanh, nen the toi, Ky si ao den co mu giap 2 sung.
  Loi dan truyen nam trong `story.c` (storyPrologue). Nhan vat chinh la hiep si tre: giap thep, ao khoac xanh huy hieu
  Ngu Tinh, ho vai vien vang, ao choang do, kiem sau lung, vong bac gan ngoc xanh tren tran.
- Tien trinh luu trong `caro_story.txt` (`cleared=N`: da qua chuong 1..N; `name=...`: ten nhan vat chinh).
- Noi dung (nhan vat, chuong, loi thoai VI/EN, kieu ban cua tung phan) nam trong `story.c`. Chan dung 18 nhan vat duoc
  **ve bang code** trong `avatar.c` (duong cong, elip...; bang `LOOKS`: mau da, toc, mat, kieu toc, mat, mieng, ao,
  phu kien), ve o do phan giai gap 3 roi thu nho cho min. Xem truoc ca bo ma khong can mo game:
  `gcc -std=c99 -O2 -I. tools/avatar_sheet.c avatar.c story.c lang.c model.c utf8.c storage.c ai.c sound.c -o avatar_sheet.exe -lgdi32 -lwinmm`
  roi `avatar_sheet.exe avatars.bmp`.

## Doi chieu voi yeu cau de bai
| Muc | Noi dung | Nam o dau |
|---|---|---|
| 4.1 | Luu/tai bang phim L/T, nhap ten file | `control.c` (promptSave/promptLoad), `storage.c` (saveGame/loadGame) |
| 4.2 | Nhan biet thang/thua/hoa sau moi nuoc di | `model.c` (checkWin, testBoard) |
| 4.3 | Hieu ung thang/hoa: day quan thang nhap nhay, dong chuc mung doi mau, nhac thang/hoa | `view.c` (winEffect), `sound.c` |
| 4.4 | Bang thong so: ten, luot, so nuoc di, thang/thua/hoa, so van, thoi gian | `view.c` (drawHud) |
| 4.5 | Menu chinh Van moi / Tai van / Lich su dau / Cai dat / Thoat | `control.c` (mainMenu), `view.c` (drawMenu) |
| Them | Am thanh chinh duoc (bat/tat + am luong 0-100%, nghe thu) | `sound.c`, man hinh Cai dat |
| Them | Luu lich su dau (ngay gio, 2 nguoi, ket qua, so nuoc, thoi gian), xem/xoa trong menu Lich su dau | `storage.c` -> `caro_history.txt` |
| Them | Doi ten nguoi choi (luu lai) | Cai dat -> `caro_settings.cfg` |
| Them | Dat ten ngay khi chon che do (truoc khi chon thoi gian): 2 nguoi -> ten nguoi choi 1 (X) roi nguoi choi 2 (O); choi voi may -> chi ten nguoi choi; Cot truyen -> ten nhan vat chinh (luu cung tien trinh trong `caro_story.txt`). De trong/Esc = giu ten mac dinh; khong cho 2 nguoi trung ten | `control.c` (askPlayerNames, askStoryName), `storage.c` (setPlayerName), `story.c` (storyPlayerName) |
| Them | Choi voi may (AI) 3 muc De / Trung binh / Kho | `ai.c` (aiChooseMove), `control.c` (newGameMenu, aiMove) |
| Them | Di lai (phim U), chi khi choi voi may | `model.c` (undoMove), `control.c` (undoVsAi) |
| Them | Gioi han thoi gian 5/10/15 phut moi ben (kieu co vua), het gio la thua | `model.c` (turnClock...), `control.c` (timeMenu, readKey), `view.c` (drawTime) |
| Them | Toan bo giao dien bang **tieng Viet co dau**; ten nguoi choi go duoc tieng Viet (toi da 20 ky tu), luu dung vao file luu / lich su / cai dat (UTF-8) | `view.c` (printText), `utf8.c`, `control.c` (readText), `storage.c` (sanitizeName) |
| Them | Chon ngon ngu **Tieng Viet / English** trong Cai dat (Enter hoac A/D), doi ngay, luu vao `caro_settings.cfg` (`lang=vi` / `lang=en`). Ten mac dinh ("Người chơi 1" <-> "Player 1") doi theo ngon ngu | `lang.c` (tr), `storage.c` (settingsSetLanguage), `control.c` (toggleLanguage) |
| Them | **Sanh cho do hoa kieu pixel art** (nhu game phieu luu ngay xua): cua so Win32 + GDI rieng, ve tren khung 400x225 diem anh roi phong vua kin man hinh (phong nguyen lan roi thu min -> van sac net, giu ti le 16:9); **mo san toan man hinh**, F11 / Alt+Enter de doi toan man hinh <-> cua so. Nen canh dem am u ve bang code (troi toi chan troi do tham, trang lanh bi may den cat ngang, nui nhon sac lanh co suong xanh xam, **lau dai ma** tren vach da: chop nghieng, thap gay, co rach, cua so xanh ma / do nhap nhay, doi bay vong quanh thap, cay chet, suong troi o chan; **tang may pixel troi tren nui** (lop sau dac, lop truoc trong suot ca ro) va **bong rong bay luon trong may** vo canh, rong gan co mat do; lau dai toi, nua phai chim trong bong, quang toi bao quanh); chu CARO giua cua so, ve tay tung o pixel (net khoi 9x11 o) vang kim vien do, co thanh kiem dam ngang; bang menu ngay ben duoi; **rong do pixel nam tren chu "RO", 2 chan quap lay luoi kiem** (ve vector chi tiet roi pixel hoa voi bang mau han che + vien toi), **co chuyen dong lap moi 4 giay**: nam ngu voi dau nam ngang tren mep tren chu "RO" (cam ty len dinh chu, mom o R, gay o O, chu lo nguyen ben duoi; canh cup, mat nham, chu "z" bay len; rong ve 2 lop: than sau chu R, dau + co tren chu) -> mo mat -> ngoi day dang canh -> ha ham phun luong lua lon (non lua 4 lop do-cam-vang-trang, mep chap chon, luoi lua tua o dau, tan lua ban ra) -> nam xuong ngu lai (32 khung ve san luc mo sanh cho, chon khung theo dong ho he thong); bang menu pixel 6 muc (Van moi, Cot truyen, Tai van, Lich su dau, Cai dat, Thoat) dung chuot hoac phim, muc dang chon truot sang phai va co thanh kiem pixel o dau; chu pixel co vien toi; tan lua bay len | `gui_lobby.c` (guiLobbyRun), `pixel_dragon.c`, `control.c` (mainMenu) |
| Them | **Toan man hinh cho ca game** (sanh cho, cua so cot truyen, man console): mo san toan man hinh, **F11** (hoac Alt+Enter) de doi toan man hinh <-> cua so, lua chon dung chung cho ca 3. Console: neu Windows mo game trong Windows Terminal thi game tu mo lai bang console co dien (conhost.exe) de dieu khien duoc; dung che do toan man hinh cua conhost (phu ca thanh tac vu), chon co chu lon nhat de khung 90 x 30 vua man hinh va dat noi dung vao giua; F11 do conhost tu xu ly -> game phat hien va sap xep lai (dung ban chup man hinh truoc khi conhost dan lai chu). Cua so cot truyen: co gian / phong to duoc, khung 1200 x 720 phong vua kin va nam giua. Bien moi truong `CARO_NO_FULLSCREEN=1` de chay o che do cua so (test giao dien dung) | `view.c` (consoleFullscreen), `main.c`, `control.c`, `gui_story.c`, `gui_lobby.c` (guiSetFullscreen) |
| Them | **Giao dien do hoa cho Van moi / Tai van / Lich su dau / Cai dat** (cung cua so sanh cho): chon che do (2 nguoi / may De, Trung binh, Kho voi chan dung doi thu) -> ten -> thoi gian -> san dau; dau may co di lai, luu van bang hop nhap ten + danh sach file; tai van co xem truoc ban co; lich su co thong ke + bang cuon; cai dat co cong tac, thanh am luong, sua ten tai cho, chon ngon ngu, toan man hinh | `gui_story.c` (guiGameRun), `storage.c` (saveBoardGame / loadBoardGame), `control.c` (mainMenu) |
| Them | Che do **Cot truyen** trong **cua so do hoa** (chuot + ban phim): 20 chuong dau voi may, mo khoa tung chuong, loi thoai kieu visual novel voi chan dung pixel art, moi phan 1 kieu ban (giay vo 30x20, ban go, ban thi dau, ban chung ket), dong ho, luu tien trinh | `gui_story.c` (cua so), `board.c` (ban co bat ky), `ai.c` (aiChooseMoveGrid), `story.c` (noi dung), `avatar.c` (chan dung) |

## Cau truc ma nguon
- `model.c/h`: du lieu ban co + luat choi (khong dung Windows nen test duoc).
- `storage.c/h`: doc/ghi file (van da luu, lich su, cai dat).
- `sound.c/h`: tu tong hop am thanh (song sin) -> WAV trong bo nho -> `PlaySound`. Am luong chinh bien do song.
- `view.c/h`: **toan bo phan ve man hinh**. Nhom tu thiet ke UI chi can sua file nay.
  Cac ham cu cua nhom (drawBoard, endMenu, endMenuBorder, printChessChar...) duoc giu nguyen; menu chinh, cai dat,
  lich su, bang thong so chi o muc toi gian de dung duoc chuc nang.
- `ai.c/h`: may chon nuoc di (chi doc ban co, khong ve man hinh, khong dung Windows nen test duoc).
  Cham diem moi o trong theo cac "cua so" 5 o (tan cong + phong thu), muc Kho them chuoi nuoc 4 (VCF) va tim kiem 4 nuoc (alpha-beta).
- `control.c/h`, `main.c`: luong game, doc phim, menu.
- `story.c/h`: nhan vat, 20 chuong, loi thoai, ngat dong, tien trinh cot truyen (khong dung Windows nen test duoc).
- `avatar.c/h`: ve chan dung 18 nhan vat (Win32 GDI, khu rang cua, luu dem theo kich thuoc).
- `board.c/h`: ban co kich thuoc bat ky (toi da 30x30) cho cot truyen: danh, tim duong thang, hoa, di lai (khong dung Windows nen test duoc).
- `gui_story.c/h`: cac man do hoa tren cua so sanh cho (Win32 + GDI): cot truyen (chon chuong, loi thoai, thi dau), van moi (2 nguoi / dau may), luu / tai van, lich su dau, cai dat.
- `lang.c/h`: **toan bo chu hien thi** cua 2 ngon ngu (Tieng Viet, English). Code goi `tr(S_...)` thay vi viet chu thang.
  Them cau moi: them ma vao `enum StrId` trong `lang.h`, roi them ban dich cho CA HAI bang trong `lang.c`
  (test logic bao loi neu thieu ban dich, neu `%d`/`%s` cua 2 ban khac nhau, hoac cau qua dai so voi man hinh).
- `utf8.c/h`: xu ly chuoi UTF-8 (dem ky tu, cat/can le theo ky tu, Backspace, so sanh khong phan biet hoa/thuong ca chu co dau).
- `tests/test_logic.c`: kiem thu phan logic (khong bat buoc de nop bai). Chay trong VS Code:
  `Terminal > Run Task... > test logic`, hoac trong cmd:
  `gcc -std=c99 -Wall -Wextra -I. tests/test_logic.c model.c storage.c sound.c ai.c utf8.c lang.c story.c avatar.c board.c -o test_logic.exe -lwinmm -lgdi32 && test_logic.exe`
- `tests/ui_test.c`: kiem thu **giao dien** tu dong - tu mo cua so game, bam phim nhu nguoi choi va doc lai
  man hinh de kiem tra 98 diem (menu, danh co, thang, luu/tai, dau may, di lai, dong ho, het gio, chu co dau, doi ngon ngu, mo / dong cua so cot truyen...).
  Chay trong thu muc rieng (huong dan o dau file); ket qua ghi vao `uitest.log`.

## Khac voi code cu
- Bo phim h/j/k/l de di chuyen (trung phim L = luu); con WASD va mui ten.
- Sua loi `checkWin` cu (tinh sai khi gan mep ban co); `printChessChar`, `drawBoard` khong con tu reset du lieu.
- Dung hang `BOARD_SIZE`, `LEFT`, `TOP` nhu huong dan.
- Bo tham so mac dinh trong khai bao ham (khong hop le trong C) -> truyen tham so ro rang.

- Dung lai ham `currPosHighlight` de to sang o dang chon (mau quan O da sua cho khop voi ban co).

## File duoc tao ra khi chay
`*.caro` (van da luu), `caro_history.txt` (lich su), `caro_settings.cfg` (cai dat). Co the mo bang Notepad.
Cac file nay rieng cho tung may nen khong dua len git (xem `.gitignore`).
