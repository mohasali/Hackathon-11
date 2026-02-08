const express = require('express');
const http = require('http');
const WebSocket = require('ws');
const path = require('path');

const app = express();
const server = http.createServer(app);
const wss = new WebSocket.Server({ server });

let currentProposal = null;
let voterTimeout = null;
let isMachineBusy = false; 

app.use(express.static(path.join(__dirname, 'public')));

app.get('/request', (req, res) => {
    res.sendFile(path.join(__dirname, 'views/request.html'));
});

app.get('/voter', (req, res) => {
    res.sendFile(path.join(__dirname, 'views/voter.html'));
});

wss.on('connection', (ws) => {
    const getVoterCount = () => Math.max(1, wss.clients.size - 2);
    
    broadcast({ type: 'USER_COUNT', count: getVoterCount() });

    ws.on('message', (message) => {
        let data;
        try {
            data = JSON.parse(message);
        } catch (e) {
            if (message.toString() === "IDLE") {
                isMachineBusy = false;
                console.log("Hardware is Ready.");
            }
            return;
        }

        if (data.action === "SUBMIT_REQUEST" && !currentProposal && !isMachineBusy) {
            const voterPool = getVoterCount();
            const threshold = Math.ceil(voterPool * 0.75); 

            currentProposal = {
                requesterWs: ws, 
                name: data.name,
                slot: data.slot,
                approvals: new Set(),
                rejects: new Set(),
                threshold: threshold,
                contribution: data.contribution,
                timeLeft: 60
            };

            broadcast({ type: 'NEW_PROPOSAL', proposal: { ...currentProposal, requesterWs: null, approvals: 0, rejects: 0 } });
            
            updateC3Screen(`T,${data.name},0,${threshold}`);

            voterTimeout = setInterval(() => {
                currentProposal.timeLeft--;
                broadcast({ type: 'TIMER_UPDATE', seconds: currentProposal.timeLeft });

                if (currentProposal.timeLeft <= 0) {
                    endProposal('TIMEOUT');
                }
            }, 1000);
        }

        if ((data.action === "APPROVE" || data.action === "REJECT") && currentProposal) {
            if (ws === currentProposal.requesterWs) return;

            if (!currentProposal.approvals.has(ws) && !currentProposal.rejects.has(ws)) {
                if (data.action === "APPROVE") currentProposal.approvals.add(ws);
                else currentProposal.rejects.add(ws);

                const appCount = currentProposal.approvals.size;
                const rejCount = currentProposal.rejects.size;
                const voterPool = getVoterCount();

                broadcast({ type: 'VOTE_UPDATE', approvals: appCount, rejects: rejCount });
                
                updateC3Screen(`T,${currentProposal.name},${appCount},${currentProposal.threshold}`);

                if (appCount >= currentProposal.threshold) {
                    endProposal('SUCCESS');
                } else if (rejCount > (voterPool - currentProposal.threshold)) {
                    endProposal('REJECTED');
                }
            }
        }
    });

    ws.on('close', () => {
        broadcast({ type: 'USER_COUNT', count: getVoterCount() });
    });
});

function endProposal(result) {
    clearInterval(voterTimeout);
    isMachineBusy = true;

    if (result === 'SUCCESS') {
        updateC3Screen(`D,${currentProposal.slot}`); 
    } else {
        updateC3Screen(`S`);
        setTimeout(() => { isMachineBusy = false; }, 4000);
    }

    if (currentProposal.requesterWs.readyState === WebSocket.OPEN) {
        currentProposal.requesterWs.send(JSON.stringify({ type: 'PERSONAL_RESULT', status: result }));
    }

    broadcast({ type: 'RESULT', status: result });
    currentProposal = null;
}

function broadcast(obj) {
    const msg = JSON.stringify(obj);
    wss.clients.forEach(c => { if (c.readyState === WebSocket.OPEN) c.send(msg); });
}

function updateC3Screen(rawString) {
    wss.clients.forEach(c => {
        if (c.readyState === WebSocket.OPEN) c.send(rawString); 
    });
}
app.get('/ping', (req, res) => {
    res.send('<h1>Server is Reachable!</h1><p>If you see this, the network is open.</p>');
});

const PORT = 8080;
server.listen(PORT, '0.0.0.0', () => {
    console.log(`Server LIVE at http://192.168.137.1:${PORT}`);
});