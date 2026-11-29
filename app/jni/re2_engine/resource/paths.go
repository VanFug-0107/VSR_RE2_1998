package resource

import (
	"os"
	"strings"
)

var (
	BASE_FOLDER        = getBaseFolder()
	COMMON_FOLDER      = BASE_FOLDER + "Common/"
	COMMON_BIN_FOLDER  = COMMON_FOLDER + "bin/"
	ROOMCUT_FILE       = COMMON_BIN_FOLDER + "roomcut.bin"
	ITEMDATA_FILE      = COMMON_BIN_FOLDER + "itemdata.bin"
	ESPDATA1_FILE      = COMMON_BIN_FOLDER + "espdat1.bin"
	ESPDATA2_FILE      = COMMON_BIN_FOLDER + "espdat2.bin"
	COMMON_DOOR_FOLDER = COMMON_FOLDER + "Door/"
	DOOR_FILE          = COMMON_DOOR_FOLDER + "Door%02x.D02"
	PL_FOLDER          = BASE_FOLDER + "Pl0/"
	LEON_MODEL_FILE    = PL_FOLDER + "PLD/PL00.PLD"
	ENEMY_FILE         = PL_FOLDER + "Emd0/EM%03x.EMD"
	RDT_FOLDER         = PL_FOLDER + "RDP/"
	RDT_FILE = RDT_FOLDER + "ROOM%01d%02x%01d.RDT"
	COMMON_DATA_FOLDER = COMMON_FOLDER + "DATP/"
	CORE_SPRITE_FILE   = COMMON_DATA_FOLDER + "CORE00.ESP"
	INVENTORY_FILE     = COMMON_DATA_FOLDER + "st0_pl.tim"
	MENU_IMAGE_FILE    = COMMON_DATA_FOLDER + "Tit_bg.adt"
	MENU_TEXT_FILE = COMMON_DATA_FOLDER + "tmojipal.bin"
	ITEMALL_FILE       = COMMON_DATA_FOLDER + "itemall.bin"
	SAVE_SCREEN_FILE   = COMMON_DATA_FOLDER + "type00.adt"
	COMMON_SOUND_FOLDER = COMMON_FOLDER + "Sound/"
)

func getBaseFolder() string {
	if data, err := os.ReadFile("/data/data/com.vanfug.vsrre2/files/data_path.txt"); err == nil {
		p := strings.TrimSpace(string(data))
		if p != "" {
			if !strings.HasSuffix(p, "/") {
				p += "/"
			}
			return p
		}
	}
	return "/sdcard/VSR_RE2_1998/data/"
}
