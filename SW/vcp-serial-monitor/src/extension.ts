import * as vscode from 'vscode';
import { SerialPort } from 'serialport';
import { loadHexBlocksStreaming } from './intelHex';

let activePort: SerialPort | null = null;
let isProgramming = false;
let cancelProgramming = false;
let loadedHexPath: string | null = null;

function formatTimestamp(): string {
    const now = new Date();
    const hh = String(now.getHours()).padStart(2, '0');
    const mm = String(now.getMinutes()).padStart(2, '0');
    const ss = String(now.getSeconds()).padStart(2, '0');
    const ms = String(now.getMilliseconds()).padStart(3, '0');
    return `${hh}:${mm}:${ss}.${ms}`;
}

function escapeNonPrintable(buf: Buffer): string {
    let out = '';
    for (let i = 0; i < buf.length; i++) {
        const b = buf[i];
        if (b >= 0x20 && b <= 0x7e) {
            out += String.fromCharCode(b);
        } else {
            out += `<${b.toString(16).toUpperCase().padStart(2, '0')}>`;
        }
    }
    return out;
}

function closePortSafe(port: SerialPort | null): Promise<void> {
    return new Promise((resolve) => {
        if (!port || !port.isOpen) {
            resolve();
            return;
        }
        port.close(() => resolve());
    });
}

function sendAndWaitAck(
    port: SerialPort,
    packet: Buffer,
    timeoutMs = 5000,
    maxRetries = 5
): Promise<boolean> {
    return new Promise((resolve, reject) => {
        let attempts = 0;
        let rxBuffer = Buffer.alloc(0);
        let timer: NodeJS.Timeout | null = null;
        let settled = false;

        const cleanup = () => {
            if (timer) {
                clearTimeout(timer);
                timer = null;
            }
            port.off('data', onData);
        };

        const armTimer = () => {
            if (timer) clearTimeout(timer);
            timer = setTimeout(() => {
                if (settled) return;
                cleanup();
                settled = true;
                reject(new Error('TIMEOUT_5S'));
            }, timeoutMs);
        };

        const tryWrite = () => {
            if (cancelProgramming) {
                cleanup();
                settled = true;
                reject(new Error('CANCELLED'));
                return;
            }
            attempts++;
            rxBuffer = Buffer.alloc(0);
            armTimer();
            port.write(packet, (err) => {
                if (err && !settled) {
                    cleanup();
                    settled = true;
                    reject(err);
                }
            });
        };

        const onData = (chunk: Buffer) => {
            if (settled) return;
            rxBuffer = Buffer.concat([rxBuffer, chunk]);

            // Chờ đủ frame kết thúc bằng 0x0D
            const crIdx = rxBuffer.indexOf(0x0d);
            if (crIdx === -1) return;

            const frame = rxBuffer.subarray(0, crIdx + 1);
            rxBuffer = rxBuffer.subarray(crIdx + 1);

            const expected = Buffer.from([0x0a, 0x4f, 0x4b, 0x0d]); // <0A>OK<0D>
            if (frame.equals(expected)) {
                cleanup();
                settled = true;
                resolve(true);
            } else if (attempts < maxRetries) {
                // Phản hồi không đúng -> gửi lại
                tryWrite();
            } else {
                cleanup();
                settled = true;
                reject(new Error(`ACK_MISMATCH_AFTER_${maxRetries}_RETRIES`));
            }
        };

        port.on('data', onData);
        tryWrite();
    });
}

export function activate(context: vscode.ExtensionContext) {
    const disposable = vscode.commands.registerCommand('vcp.openMonitor', () => {
        const panel = vscode.window.createWebviewPanel(
            'vcpSerialMonitor',
            'USB VCP Monitor',
            vscode.ViewColumn.One,
            { enableScripts: true, retainContextWhenHidden: true }
        );

        panel.webview.html = getWebviewContent();

        const postLog = (dir: 'TX' | 'RX', buf: Buffer) => {
            const line = `[${formatTimestamp()}][${dir}] ${escapeNonPrintable(buf)}\n`;
            panel.webview.postMessage({ command: 'logLine', text: line, kind: dir.toLowerCase() });
        };

        panel.webview.onDidReceiveMessage(
            async (message) => {
                switch (message.command) {
                    case 'scanPorts': {
                        try {
                            const ports = await SerialPort.list();
                            panel.webview.postMessage({ command: 'portsList', ports });
                        } catch (err: any) {
                            panel.webview.postMessage({
                                command: 'logError',
                                text: `Lỗi quét cổng: ${err.message}`
                            });
                        }
                        break;
                    }

                    case 'connect': {
                        if (isProgramming) return;
                        await closePortSafe(activePort);

                        const port = new SerialPort({
                            path: message.port,
                            baudRate: Number(message.baudRate),
                            autoOpen: false
                        });
                        activePort = port;

                        port.open((err) => {
                            if (err) {
                                panel.webview.postMessage({
                                    command: 'status',
                                    connected: false,
                                    text: `Lỗi mở cổng: ${err.message}`
                                });
                                return;
                            }
                            panel.webview.postMessage({
                                command: 'status',
                                connected: true,
                                text: `Đã kết nối ${message.port} @ ${message.baudRate}`
                            });
                        });

                        port.on('data', (data: Buffer) => {
                            if (!isProgramming) {
                                postLog('RX', data);
                            }
                        });

                        port.on('close', () => {
                            if (!isProgramming) {
                                panel.webview.postMessage({
                                    command: 'status',
                                    connected: false,
                                    text: 'Đã ngắt kết nối.'
                                });
                            }
                        });

                        port.on('error', (err) => {
                            panel.webview.postMessage({
                                command: 'logError',
                                text: `Serial Error: ${err.message}`
                            });
                        });
                        break;
                    }

                    case 'disconnect': {
                        await closePortSafe(activePort);
                        activePort = null;
                        break;
                    }

                    case 'sendData': {
                        if (isProgramming) {
                            panel.webview.postMessage({
                                command: 'logError',
                                text: 'Đang ở chế độ DFU Program.'
                            });
                            return;
                        }
                        if (!activePort || !activePort.isOpen) {
                            panel.webview.postMessage({
                                command: 'logError',
                                text: 'Chưa kết nối cổng VCP nào!'
                            });
                            return;
                        }
                        const payload = Buffer.from(
                            message.text + (message.lineEnding || ''),
                            'utf8'
                        );
                        activePort.write(payload, (err) => {
                            if (err) {
                                panel.webview.postMessage({
                                    command: 'logError',
                                    text: `Lỗi gửi: ${err.message}`
                                });
                                return;
                            }
                            postLog('TX', payload);
                        });
                        break;
                    }

                    case 'loadHex': {
                        const uris = await vscode.window.showOpenDialog({
                            canSelectMany: false,
                            filters: { 'Intel HEX files': ['hex'] },
                            title: 'Chọn file HEX cho PIC16F877A'
                        });
                        if (!uris || uris.length === 0) return;

                        loadedHexPath = uris[0].fsPath;
                        await closePortSafe(activePort);
                        activePort = null;

                        panel.webview.postMessage({
                            command: 'hexLoaded',
                            filePath: loadedHexPath,
                            statusText: 'Đã chọn file HEX. Sẽ nạp lại khi nhấn Program.'
                        });
                        break;
                    }

                    case 'program': {
                        if (isProgramming) return;
                        if (!loadedHexPath) {
                            panel.webview.postMessage({
                                command: 'logError',
                                text: 'Chưa chọn file HEX!'
                            });
                            return;
                        }
                        if (!message.port) {
                            panel.webview.postMessage({
                                command: 'logError',
                                text: 'Vui lòng chọn cổng VCP trước khi Program!'
                            });
                            return;
                        }

                        isProgramming = true;
                        cancelProgramming = false;
                        await closePortSafe(activePort);

                        let blocks;
                        let recordCount = 0;
                        try {
                            const parsed = loadHexBlocksStreaming(loadedHexPath);
                            blocks = parsed.blocks;
                            recordCount = parsed.recordCount;
                        } catch (err: any) {
                            isProgramming = false;
                            panel.webview.postMessage({
                                command: 'logError',
                                text: `Lỗi đọc/giải mã HEX: ${err.message}`
                            });
                            panel.webview.postMessage({
                                command: 'dfuState',
                                running: false,
                                enableConnect: true,
                                statusText: `Lỗi đọc HEX: ${err.message}`
                            });
                            return;
                        }

                        const dfuPort = new SerialPort({
                            path: message.port,
                            baudRate: 1000000,
                            autoOpen: false
                        });
                        activePort = dfuPort;

                        panel.webview.postMessage({
                            command: 'dfuState',
                            running: true,
                            progress: 0,
                            statusText: `Đã nạp lại HEX (${recordCount} records, ${blocks.length} blocks). Đang mở ${message.port} @ 1000000bps...`
                        });

                        try {
                            await new Promise<void>((resolve, reject) => {
                                dfuPort.open((err) => (err ? reject(err) : resolve()));
                            });

                            let expectedNextAddr: number | null = null;
                            const total = blocks.length;

                            for (let i = 0; i < total; i++) {
                                const blk = blocks[i];

                                if (expectedNextAddr === null || blk.address !== expectedNextAddr) {
                                    const addrHex = blk.address
                                        .toString(16)
                                        .toUpperCase()
                                        .padStart(8, '0');
                                    const addrMsg = Buffer.from(`\n@${addrHex}\r`, 'ascii');
                                    postLog('TX', addrMsg);
                                    await sendAndWaitAck(dfuPort, addrMsg, 5000, 5);
                                }

                                const dataHex = blk.bytes
                                    .map((b) => b.toString(16).toUpperCase().padStart(2, '0'))
                                    .join('');
                                const dataMsg = Buffer.from(`\n:0A${dataHex}\r`, 'ascii');
                                postLog('TX', dataMsg);
                                await sendAndWaitAck(dfuPort, dataMsg, 5000, 5);

                                expectedNextAddr = blk.address + 4;

                                const pct = Math.min(
                                    100,
                                    Math.round(((i + 1) / Math.max(total, 1)) * 100)
                                );
                                panel.webview.postMessage({
                                    command: 'dfuProgress',
                                    progress: pct,
                                    statusText: `Đang nạp 0x${blk.address
                                        .toString(16)
                                        .toUpperCase()
                                        .padStart(8, '0')} (${pct}%)`
                                });
                            }

                            const endMsg = Buffer.from('\n@FFFFFFFF\r', 'ascii');
                            postLog('TX', endMsg);
                            await sendAndWaitAck(dfuPort, endMsg, 5000, 5);

                            await closePortSafe(dfuPort);
                            activePort = null;
                            panel.webview.postMessage({
                                command: 'dfuState',
                                running: false,
                                progress: 100,
                                enableConnect: true,
                                statusText: 'Program hoàn tất!'
                            });
                        } catch (err: any) {
                            await closePortSafe(dfuPort);
                            activePort = null;
                            panel.webview.postMessage({
                                command: 'logError',
                                text: `DFU thất bại: ${err.message}`
                            });
                            panel.webview.postMessage({
                                command: 'dfuState',
                                running: false,
                                enableConnect: true,
                                statusText: `Lỗi Program: ${err.message}`
                            });
                        } finally {
                            isProgramming = false;
                        }
                        break;
                    }
                }
            },
            undefined,
            context.subscriptions
        );

        panel.onDidDispose(async () => {
            cancelProgramming = true;
            await closePortSafe(activePort);
            activePort = null;
        });
    });

    context.subscriptions.push(disposable);
}

export function deactivate() {
    cancelProgramming = true;
    if (activePort && activePort.isOpen) {
        activePort.close();
    }
}

function getWebviewContent(): string {
    return /*html*/`
    <!DOCTYPE html>
    <html lang="vi">
    <head>
        <meta charset="UTF-8">
        <style>
            body {
                font-family: var(--vscode-font-family);
                color: var(--vscode-foreground);
                background: var(--vscode-editor-background);
                padding: 10px;
                display: flex;
                flex-direction: column;
                height: 96vh;
                box-sizing: border-box;
                gap: 8px;
            }
            .top-row {
                display: flex;
                justify-content: space-between;
                gap: 10px;
                flex-wrap: wrap;
                align-items: center;
            }
            .group { display: flex; gap: 6px; align-items: center; flex-wrap: wrap; }
            select, input, button {
                background: var(--vscode-input-background);
                color: var(--vscode-input-foreground);
                border: 1px solid var(--vscode-input-border);
                padding: 4px 8px;
                border-radius: 2px;
            }
            button {
                background: var(--vscode-button-background);
                color: var(--vscode-button-foreground);
                border: none;
                cursor: pointer;
            }
            button:disabled { opacity: 0.45; cursor: not-allowed; }
            button.danger { background: #a1260d; }
            #hexPath { width: 220px; }
            #terminal {
                flex: 1;
                background: var(--vscode-terminal-background, #1e1e1e);
                font-family: var(--vscode-editor-font-family, monospace);
                font-size: 12.5px;
                padding: 8px;
                border: 1px solid var(--vscode-panel-border);
                overflow-y: auto;
                white-space: pre-wrap;
                word-break: break-all;
            }
            .tx { color: #569cd6; }
            .rx { color: #ce9178; }
            .err { color: #f48771; }
            .sys { color: #4ec9b0; }
            .tx-bar { display: flex; gap: 6px; }
            #txInput { flex: 1; }
            .footer { display: flex; align-items: center; gap: 12px; font-size: 12px; }
            progress { width: 220px; height: 14px; }
        </style>
    </head>
    <body>
        <div class="top-row">
            <div class="group">
                <select id="portSelect" style="min-width: 170px;">
                    <option value="">Không tìm thấy cổng</option>
                </select>
                <button id="scanBtn">Quét cổng</button>
                <select id="baudSelect">
                    <option value="9600">9600</option>
                    <option value="19200">19200</option>
                    <option value="38400">38400</option>
                    <option value="57600">57600</option>
                    <option value="115200" selected>115200</option>
                    <option value="921600">921600</option>
                </select>
                <button id="connectBtn">Kết nối</button>
                <button id="clearBtn">Xóa màn hình</button>
            </div>
            <div class="group">
                <input id="hexPath" type="text" readonly placeholder="Chưa chọn file .hex" />
                <button id="loadHexBtn">Load Hex</button>
                <button id="programBtn" disabled>Program</button>
            </div>
        </div>

        <div id="terminal"></div>

        <div class="tx-bar">
            <input id="txInput" type="text" placeholder="Nhập dữ liệu cần gửi..." />
            <select id="lineEnding">
                <option value="">None</option>
                <option value="\n">LF</option>
                <option value="\r">CR</option>
                <option value="\r\n" selected>CRLF (\r\n)</option>
            </select>
            <button id="sendBtn">Gửi</button>
        </div>

        <div class="footer">
            <span id="statusBar">Trạng thái: Chưa kết nối</span>
            <progress id="dfuProgress" value="0" max="100"></progress>
        </div>

        <script>
            const vscode = acquireVsCodeApi();
            let isConnected = false;

            const portSelect = document.getElementById('portSelect');
            const baudSelect = document.getElementById('baudSelect');
            const scanBtn = document.getElementById('scanBtn');
            const connectBtn = document.getElementById('connectBtn');
            const clearBtn = document.getElementById('clearBtn');
            const hexPath = document.getElementById('hexPath');
            const loadHexBtn = document.getElementById('loadHexBtn');
            const programBtn = document.getElementById('programBtn');
            const terminal = document.getElementById('terminal');
            const txInput = document.getElementById('txInput');
            const lineEnding = document.getElementById('lineEnding');
            const sendBtn = document.getElementById('sendBtn');
            const statusBar = document.getElementById('statusBar');
            const dfuProgress = document.getElementById('dfuProgress');

            function appendLog(text, cls = '') {
                const span = document.createElement('span');
                if (cls) span.className = cls;
                span.textContent = text;
                terminal.appendChild(span);
                terminal.scrollTop = terminal.scrollHeight;
            }

            vscode.postMessage({ command: 'scanPorts' });

            scanBtn.onclick = () => vscode.postMessage({ command: 'scanPorts' });
            clearBtn.onclick = () => { terminal.innerHTML = ''; };

            connectBtn.onclick = () => {
                if (!isConnected) {
                    if (!portSelect.value) {
                        appendLog('[Lỗi] Chưa chọn cổng VCP.\\n', 'err');
                        return;
                    }
                    vscode.postMessage({
                        command: 'connect',
                        port: portSelect.value,
                        baudRate: baudSelect.value
                    });
                } else {
                    vscode.postMessage({ command: 'disconnect' });
                }
            };

            loadHexBtn.onclick = () => vscode.postMessage({ command: 'loadHex' });
            programBtn.onclick = () => vscode.postMessage({ command: 'program', port: portSelect.value });

            function sendTx() {
                if (!txInput.value) return;
                vscode.postMessage({
                    command: 'sendData',
                    text: txInput.value,
                    lineEnding: lineEnding.value
                });
                txInput.value = '';
            }
            sendBtn.onclick = sendTx;
            txInput.onkeypress = (e) => { if (e.key === 'Enter') sendTx(); };

            window.addEventListener('message', (event) => {
                const msg = event.data;
                switch (msg.command) {
                    case 'portsList': {
                        portSelect.innerHTML = '';
                        if (!msg.ports.length) {
                            portSelect.innerHTML = '<option value="">Không tìm thấy cổng</option>';
                        } else {
                            msg.ports.forEach((p) => {
                                const opt = document.createElement('option');
                                opt.value = p.path;
                                opt.textContent = p.friendlyName ? \`\${p.path} (\${p.friendlyName})\` : p.path;
                                portSelect.appendChild(opt);
                            });
                        }
                        break;
                    }
                    case 'status': {
                        isConnected = msg.connected;
                        connectBtn.disabled = false;
                        connectBtn.textContent = isConnected ? 'Ngắt kết nối' : 'Kết nối';
                        connectBtn.classList.toggle('danger', isConnected);
                        statusBar.textContent = 'Trạng thái: ' + msg.text;
                        appendLog(\`[\${msg.text}]\\n\`, 'sys');
                        break;
                    }
                    case 'hexLoaded': {
                        hexPath.value = msg.filePath;
                        isConnected = false;
                        connectBtn.textContent = 'Kết nối';
                        connectBtn.classList.remove('danger');
                        connectBtn.disabled = true;
                        programBtn.disabled = false;
                        dfuProgress.value = 0;
                        statusBar.textContent = 'Trạng thái: ' + msg.statusText;
                        appendLog(\`[DFU] \${msg.statusText}\\n\`, 'sys');
                        break;
                    }
                    case 'dfuState': {
                        loadHexBtn.disabled = msg.running;
                        programBtn.disabled = msg.running;
                        scanBtn.disabled = msg.running;
                        if (typeof msg.progress === 'number') dfuProgress.value = msg.progress;
                        if (msg.enableConnect) connectBtn.disabled = false;
                        statusBar.textContent = 'Trạng thái: ' + msg.statusText;
                        appendLog(\`[DFU] \${msg.statusText}\\n\`, 'sys');
                        break;
                    }
                    case 'dfuProgress': {
                        dfuProgress.value = msg.progress;
                        statusBar.textContent = 'Trạng thái: ' + msg.statusText;
                        break;
                    }
                    case 'logLine': {
                        appendLog(msg.text, msg.kind);
                        break;
                    }
                    case 'logError': {
                        appendLog(\`[Lỗi] \${msg.text}\\n\`, 'err');
                        break;
                    }
                }
            });
        </script>
    </body>
    </html>`;
}
