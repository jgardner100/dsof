typedef unsigned char Byte;
typedef unsigned long ULong;
typedef unsigned long InfoRef;
typedef unsigned long Date;
typedef unsigned short UShort;

struct PackageDirectory {
	Byte signature[8];
	ULong reserved1;
	ULong flags;
	ULong version;
	InfoRef copyright;
	InfoRef name;
	ULong size;
	Date creationDate;
	ULong reserved2;
	ULong reserved3;
	ULong directorySize;
	ULong numParts;
};

#define kPAutoRemoveFlag			0x80000000
#define kCopyProtectFlag 		0x40000000
#define kNoCompressionFlag		0x10000000
#define kRelocationFlag			0x04000000
#define kUseFasterCompressionFlag	0x02000000

struct PartEntry {
	ULong offset;
	ULong size;
	ULong size2;
	ULong type;
	ULong reserved1;
	ULong flags;
	InfoRef info;
	ULong reserved2;
};

#define kProtocolPart			0x00000000
#define kNOSPart			0x00000001
#define kRawPart			0x00000002
#define kAutoLoadFlag			0x00000010
#define kAutoRemoveFlag			0x00000020
#define kNotifyFlag			0x00000080
#define kAutoCopyFlag			0x00000100

struct RelocationHeader {
	ULong reserved;
	ULong relocationSize;
	ULong pageSize;
	ULong numEntries;
	ULong baseAddress;
};

struct RelocationSet {
	UShort pageNumber;
	UShort offsetCount;
};

