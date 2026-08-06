SUPPORT_CHIP := 
SUPPORT_CHIP += xm7506v13 xm7605v11 xm7605v12 xm7605v13 xm7606v13
SUPPORT_CHIP += xm1221v101 xm1221v103 xm1221v105

UBOOT_FILE := uboot.bin

ifeq ($(AES_ENC), true)
UBOOT_SIGNED_FILE := uboot_$(CHIP)_sig_enc.bin
else
UBOOT_SIGNED_FILE := uboot_$(CHIP)_sig.bin
endif

all: rsa4096pem_gen uboot_rsa_sig.bin

rsa4096pem_gen:
	@./rsa4096pem.sh

uboot_rsa_sig.bin: rsa4096pem_gen
ifeq ($(findstring $(CHIP),$(SUPPORT_CHIP)),)
	$(error you must set valid CHIP:$(SUPPORT_CHIP)!)
endif
	./create_secure_boot_v3.sh $(UBOOT_FILE) $(UBOOT_SIGNED_FILE) $(AES_ENC)

clean:
	rm -fr output/

distclean:clean
	rm -fr rsa4096pem/
	rm -rf aes_otp_cfg.txt
