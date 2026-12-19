# English UI string -> Thai. Writes ELText.cpp with \u escapes so the source stays ASCII.
T = [
("Fight night at the stadium", "ศึกมวยคืนนี้ ณ เวทีมวย"),
("3D Muay Thai. Punch, kick, knee and elbow your way through three rounds against the blue corner.",
 "มวยไทยสามมิติ ใช้หมัด เท้า เข่า และศอก ชกให้ครบสามยก กับนักมวยมุมน้ำเงิน"),
("Opponent", "คู่ชก"),
("Novice", "มือใหม่"), ("Fighter", "นักมวย"), ("Champion", "แชมป์"),
("Lek the rookie", "เล็ก ดาวรุ่ง"), ("Kraisorn", "ไกรสร"), ("Iron Shin Phet", "เพชร แข้งเหล็ก"),
("Fight", "เริ่มชก"),
("Sound: on", "เสียง: เปิด"), ("Sound: off", "เสียง: ปิด"),
("How to fight", "วิธีเล่น"), ("Close help", "ปิดวิธีเล่น"),
("Best played with your phone held sideways.", "เล่นได้ดีที่สุดเมื่อถือโทรศัพท์แนวนอน"),
("Your record: {0} won, {1} lost.", "สถิติของคุณ: ชนะ {0} แพ้ {1}"),
("Your record: {0} won, {1} lost, {2} drawn.", "สถิติของคุณ: ชนะ {0} แพ้ {1} เสมอ {2}"),
("Joystick", "จอยสติ๊ก"),
("Right steps in, left steps back, up and down circle around", "ขวา เดินเข้า ซ้าย ถอยหลัง ขึ้นและลง เดินวนรอบคู่ชก"),
("Punch", "หมัด"),
("Tap for jab, tap again for the cross", "แตะครั้งแรก หมัดแย็บ แตะอีกครั้ง หมัดตรง"),
("Kicks", "เตะ"),
("Lead: fast kick with the front leg. Rear: slow, heavy roundhouse with the back leg",
 "เตะหน้า: เตะเร็ว ด้วยขาหน้า เตะหลัง: เตะตัดหนัก แต่ช้า ด้วยขาหลัง"),
("Teep", "ถีบ"),
("Push kick that shoves them away", "ถีบดันคู่ชก ให้ถอยออกไป"),
("Knee, Elbow", "เข่า ศอก"),
("Close range, big damage", "ระยะประชิด แรงมาก"),
("Block", "ป้องกัน"),
("Hold to guard; costs stamina", "กดค้างเพื่อตั้งการ์ด ใช้พลังกาย"),
("Keyboard", "คีย์บอร์ด"),
("A D move, W S circle, J punch, H K lead/rear kick, L teep, U knee, I elbow, Space block, P pause",
 "A D เดิน, W S เดินวน, J หมัด, H K เตะหน้า/หลัง, L ถีบ, U เข่า, I ศอก, Space ป้องกัน, P หยุดพัก"),
("Hitting them while they throw is a counter for extra damage. Strikes are weak when your blue stamina bar is empty.",
 "ออกอาวุธสวน ตอนคู่ชกกำลังออกอาวุธ จะแรงกว่าปกติ เมื่อแถบพลังกายสีฟ้าหมด อาวุธของคุณจะเบาลง"),
("You", "คุณ"),
("Round {0} of 3", "ยกที่ {0} จาก 3"),
("Round {0}", "ยกที่ {0}"),
("Even round", "ยกนี้เสมอ"), ("Your round", "คุณชนะยกนี้"), ("Blue round", "มุมน้ำเงินชนะยกนี้"),
("KO!", "น็อก!"), ("Fight!", "ชก!"), ("Counter", "สวนกลับ"), ("{0} hit combo", "คอมโบ {0} ครั้ง"),
("You win", "คุณชนะ"), ("You lose", "คุณแพ้"), ("Draw", "เสมอ"),
("Knockout in round {0} against {1}.", "ชนะน็อก {1} ในยกที่ {0}"),
("Knocked out in round {0} against {1}.", "ถูก {1} ชนะน็อก ในยกที่ {0}"),
("Decision after {0} rounds, rounds won {1} to {2}.", "ตัดสินคะแนน หลังครบ {0} ยก ชนะ {1} ต่อ {2} ยก"),
("Strikes landed", "เข้าเป้า"), ("Best combo", "คอมโบสูงสุด"), ("Damage dealt", "ความเสียหาย"),
("Rematch", "ชกอีกครั้ง"), ("Change opponent", "เปลี่ยนคู่ชก"),
("Paused", "หยุดพัก"), ("Resume", "ชกต่อ"), ("Quit fight", "ออกจากการชก"),
("Elbow", "ศอก"), ("Knee", "เข่า"), ("Lead Kick", "เตะหน้า"), ("Rear Kick", "เตะหลัง"),
("Thai", "ไทย"),
]
def esc(s):
    return ''.join(c if ord(c) < 128 and c not in '"\\' else ('\\' + c if c in '"\\' else '\\u%04X' % ord(c)) for c in s)
keys = [k for k, _ in T]
assert len(keys) == len(set(keys))
rows = '\n'.join('\t\t{ TEXT("%s"),\n\t\t  TEXT("%s") },' % (esc(e), esc(t)) for e, t in T)
src = '''// Generated from Scripts/thai_table.py: edit the table there and run it. The Thai is written as \\u escapes
// so this file stays ASCII whatever code page the compiler assumes.
#include "ELText.h"

namespace EL
{
	int32 Lang = 0;

	FString Tr(const TCHAR* En)
	{
		if (Lang != 1) return En;
		static const TCHAR* Pairs[][2] =
		{
%s
		};
		static TMap<FString, FString> Th;
		if (Th.IsEmpty())
			for (const auto& P : Pairs) Th.Add(P[0], P[1]);
		if (const FString* S = Th.Find(En)) return *S;
		return En;
	}

	FString Trf(const TCHAR* En, const FStringFormatOrderedArguments& Args)
	{
		return FString::Format(*Tr(En), Args);
	}
}
''' % rows
import sys
open(sys.argv[1], 'w', encoding='ascii', newline='\r\n').write(src)
print(len(T), 'strings')
