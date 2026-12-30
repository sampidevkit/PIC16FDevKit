import * as fs from 'fs';

export interface HexWordBlock {
    address: number; // Luôn chia hết cho 4 (byte address)
    bytes: [number, number, number, number]; // Mặc định 0xFF nếu thiếu byte
}

/**
 * Đọc và giải mã trực tiếp file Intel HEX cho PIC16F877A (không cấp phát vùng nhớ giả lập).
 * Trả về danh sách block 4-byte đã lọc bỏ các block toàn 0xFF.
 */
export function loadHexBlocksStreaming(filePath: string): {
    blocks: HexWordBlock[];
    recordCount: number;
} {
    const content = fs.readFileSync(filePath, 'utf8');
    const lines = content.split(/\r?\n/);

    // Chỉ lưu các byte thực sự có trong file HEX (sparse map)
    const byteMap = new Map<number, number>();
    let extLinearAddr = 0;
    let recordCount = 0;

    for (const rawLine of lines) {
        const line = rawLine.trim();
        if (!line.startsWith(':')) continue;

        const byteCount = parseInt(line.slice(1, 3), 16);
        const address = parseInt(line.slice(3, 7), 16);
        const recordType = parseInt(line.slice(7, 9), 16);
        const dataHex = line.slice(9, 9 + byteCount * 2);

        recordCount++;

        if (recordType === 0x01) {
            break; // EOF
        } else if (recordType === 0x04) {
            extLinearAddr = parseInt(dataHex.slice(0, 4), 16) << 16;
        } else if (recordType === 0x00) {
            const base = extLinearAddr + address;
            for (let i = 0; i < byteCount; i++) {
                const val = parseInt(dataHex.slice(i * 2, i * 2 + 2), 16);
                byteMap.set(base + i, val);
            }
        }
    }

    // Gom theo block 4-byte aligned (chia hết cho 4)
    const alignedMap = new Map<number, [number, number, number, number]>();
    for (const [addr, val] of byteMap.entries()) {
        const blockAddr = addr & ~0x3;
        const offset = addr & 0x3;
        let block = alignedMap.get(blockAddr);
        if (!block) {
            block = [0xff, 0xff, 0xff, 0xff];
            alignedMap.set(blockAddr, block);
        }
        block[offset] = val;
    }

    // Giải phóng byteMap sớm
    byteMap.clear();

    const sortedAddrs = Array.from(alignedMap.keys()).sort((a, b) => a - b);
    const blocks: HexWordBlock[] = [];

    for (const addr of sortedAddrs) {
        const bytes = alignedMap.get(addr)!;
        // Bỏ qua nếu cả 4 byte đều là 0xFF
        if (bytes[0] === 0xff && bytes[1] === 0xff && bytes[2] === 0xff && bytes[3] === 0xff) {
            continue;
        }
        blocks.push({ address: addr, bytes });
    }

    return { blocks, recordCount };
}
