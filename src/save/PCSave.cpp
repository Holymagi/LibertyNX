#define WITHWINDOWS
#include "common.h"
#include "crossplatform.h"

#include "FileMgr.h"
#include "Font.h"
#ifdef MORE_LANGUAGES
#include "Game.h"
#endif
#include "GenericGameStorage.h"
#include "Messages.h"
#include "PCSave.h"
#include "AtomicFile.h"
#include "Text.h"
#include "DevMenu.h"

const char* _psGetUserFilesFolder();

C_PcSave PcSaveHelper;

void
C_PcSave::SetSaveDirectory(const char *path)
{
	sprintf(DefaultPCSaveFileName, "%s\\%s", path, "GTA3sf");
}

bool
C_PcSave::DeleteSlot(int32 slot)
{
#ifdef FIX_BUGS
	char FileName[MAX_PATH];
#else
	char FileName[200];
#endif

	PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
	sprintf(FileName, "%s%i.b", DefaultPCSaveFileName, slot + 1);
#ifdef ATOMIC_SAVES
	AtomicFile::Delete(FileName);
#else
	DeleteFile(FileName);
#endif
	SlotSaveDate[slot][0] = '\0';
	return true;
}

#ifdef ATOMIC_SAVES
// A save ends with the sum of all bytes before it. CFileMgr can't tell that a write failed, reading
// the whole file back can.
static bool
IsSaveFileValid(const char *path)
{
	FILE *file = fopen(path, "rb");
	if (file == nil)
		return false;

	uint8 buffer[4096];
	uint8 last[sizeof(uint32)];
	uint32 sum = 0;
	size_t total = 0, count;
	while ((count = fread(buffer, 1, sizeof(buffer), file)) != 0)
		for (size_t i = 0; i < count; i++, total++) {
			uint8 &oldest = last[total % sizeof(last)];
			if (total >= sizeof(last))
				sum += oldest;
			oldest = buffer[i];
		}
	fclose(file);

	if (total <= sizeof(last))
		return false;
	uint32 stored = 0;
	for (size_t i = 0; i < sizeof(last); i++)
		stored |= (uint32)last[(total + i) % sizeof(last)] << (8 * i);
	return stored == sum;
}

bool
C_PcSave::SaveSlot(int32 slot)
{
	MakeValidSaveName(slot);
	nErrorCode = SAVESTATUS_SUCCESSFUL;
#ifdef DEV_MENU
	// the save for a mission retry isn't one of the player's, and saving stays locked after it loads
	if (slot < SLOT_COUNT && !CSaveGuard::CanSave()) {
		nErrorCode = SAVESTATUS_ERR_SAVE_CREATE;
		return false;
	}
#endif
	_psGetUserFilesFolder();

	char tempName[MAX_PATH];
	AtomicFile::GetTempPath(tempName, ValidSaveName);
	int file = AtomicFile::HasFreeSpace(ValidSaveName, SIZE_OF_ONE_GAME_IN_BYTES) ? CFileMgr::OpenFile(tempName, "wb") : 0;
	if (file == 0) {
		nErrorCode = SAVESTATUS_ERR_SAVE_CREATE;
		return false;
	}

#ifdef MISSION_REPLAY
	if (!IsQuickSave)
#endif
		DoGameSpecificStuffBeforeSave();

	bool isWritten = GenericSave(file);
	if (CFileMgr::CloseFile(file) != 0 && isWritten) {
		nErrorCode = SAVESTATUS_ERR_SAVE_CLOSE;
		return false;
	}
	if (!isWritten)
		return false;
	if (!AtomicFile::Commit(ValidSaveName, IsSaveFileValid)) {
		nErrorCode = SAVESTATUS_ERR_SAVE_WRITE;
		return false;
	}
	debug("Saved %s\n", ValidSaveName);
	return true;
}
#else
bool
C_PcSave::SaveSlot(int32 slot)
{
	MakeValidSaveName(slot);
	PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
	_psGetUserFilesFolder();
	int file = CFileMgr::OpenFile(ValidSaveName, "wb");
	if (file != 0) {
#ifdef MISSION_REPLAY
		if (!IsQuickSave)
#endif
			DoGameSpecificStuffBeforeSave();
		if (GenericSave(file)) {
			if (!!CFileMgr::CloseFile(file))
				nErrorCode = SAVESTATUS_ERR_SAVE_CLOSE;
			return true;
		}

		return false;
	}
	PcSaveHelper.nErrorCode = SAVESTATUS_ERR_SAVE_CREATE;
	return false;
}
#endif

bool
C_PcSave::PcClassSaveRoutine(int32 file, uint8 *data, uint32 size)
{
	CFileMgr::Write(file, (const char*)&size, sizeof(size));
	if (CFileMgr::GetErrorReadWrite(file)) {
		nErrorCode = SAVESTATUS_ERR_SAVE_WRITE;
		strncpy(SaveFileNameJustSaved, ValidSaveName, sizeof(ValidSaveName) - 1);
		return false;
	}

	CFileMgr::Write(file, (const char*)data, align4bytes(size));
	CheckSum += (uint8) size;
	CheckSum += (uint8) (size >> 8);
	CheckSum += (uint8) (size >> 16);
	CheckSum += (uint8) (size >> 24);
	for (int i = 0; i < align4bytes(size); i++) {
		CheckSum += *data++;
	}
	if (CFileMgr::GetErrorReadWrite(file)) {
		nErrorCode = SAVESTATUS_ERR_SAVE_WRITE;
		strncpy(SaveFileNameJustSaved, ValidSaveName, sizeof(ValidSaveName) - 1);
		return false;
	}

	return true;
}

void
C_PcSave::PopulateSlotInfo()
{
	for (int i = 0; i < SLOT_COUNT; i++) {
		Slots[i + 1] = SLOT_EMPTY;
		SlotFileName[i][0] = '\0';
		SlotSaveDate[i][0] = '\0';
	}
	for (int i = 0; i < SLOT_COUNT; i++) {
#ifdef FIX_BUGS
		char savename[MAX_PATH];
#else
		char savename[52];
#endif
		struct {
			int size;
			wchar FileName[24];
			SYSTEMTIME SaveDateTime;
		} header;
		sprintf(savename, "%s%i%s", DefaultPCSaveFileName, i + 1, ".b");
#ifdef ATOMIC_SAVES
		AtomicFile::Recover(savename, IsSaveFileValid);
#endif
		int file = CFileMgr::OpenFile(savename, "rb");
		if (file != 0) {
			CFileMgr::Read(file, (char*)&header, sizeof(header));
			if (strncmp((char*)&header, TopLineEmptyFile, sizeof(TopLineEmptyFile)-1) != 0) {
				Slots[i + 1] = SLOT_OK;
				memcpy(SlotFileName[i], &header.FileName, sizeof(header.FileName));
				
				SlotFileName[i][24] = '\0';
			}
			CFileMgr::CloseFile(file);
		}
		if (Slots[i + 1] == SLOT_OK) {
			if (CheckDataNotCorrupt(i, savename)) {
#ifdef FIX_INCOMPATIBLE_SAVES
				if (!FixSave(i, GetSaveType(savename))) {
					CMessages::InsertNumberInString(TheText.Get("FEC_SLC"), i + 1, -1, -1, -1, -1, -1, SlotFileName[i]);
					Slots[i + 1] = SLOT_CORRUPTED;
					continue;
				}
#endif
				SYSTEMTIME st;
				memcpy(&st, &header.SaveDateTime, sizeof(SYSTEMTIME));
				const char *month;
				switch (st.wMonth)
				{
				case 1: month = "JAN"; break;
				case 2: month = "FEB"; break;
				case 3: month = "MAR"; break;
				case 4: month = "APR"; break;
				case 5: month = "MAY"; break;
				case 6: month = "JUN"; break;
				case 7: month = "JUL"; break;
				case 8: month = "AUG"; break;
				case 9: month = "SEP"; break;
				case 10: month = "OCT"; break;
				case 11: month = "NOV"; break;
				case 12: month = "DEC"; break;
				default: assert(0);
				}
				char date[70];
#ifdef MORE_LANGUAGES
				if (CGame::japaneseGame)
					sprintf(date, "%02d %02d %04d %02d:%02d:%02d", st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute, st.wSecond);
				else
#endif // MORE_LANGUAGES
					sprintf(date, "%02d %s %04d %02d:%02d:%02d", st.wDay, UnicodeToAsciiForSaveLoad(TheText.Get(month)), st.wYear, st.wHour, st.wMinute, st.wSecond);
				AsciiToUnicode(date, SlotSaveDate[i]);

			} else {
				CMessages::InsertNumberInString(TheText.Get("FEC_SLC"), i + 1, -1, -1, -1, -1, -1, SlotFileName[i]);
				Slots[i + 1] = SLOT_CORRUPTED;
			}
		}
	}
}
