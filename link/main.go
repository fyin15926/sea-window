// Sea Window's optional network companion. No listening ports or files. Its
// anonymous stdin/stdout pipes are owned by a single copy of the desktop app.
package main

import (
	"bufio"
	"context"
	"crypto/aes"
	"crypto/cipher"
	"crypto/ecdh"
	"crypto/hkdf"
	"crypto/rand"
	"crypto/sha256"
	"encoding/base32"
	"encoding/base64"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"os"
	"strings"
	"time"
	"unicode/utf8"
)

const service = "https://ntfy.sh/"

var codebook = base32.StdEncoding.WithPadding(base32.NoPadding)
var b64 = base64.RawURLEncoding

func emit(name, value string) { fmt.Println(name + "\t" + value) }
func randomCode() string {
	b := make([]byte, 16)
	rand.Read(b)
	return codebook.EncodeToString(b)
}
func parseCode(s string) []byte {
	s = strings.ToUpper(strings.NewReplacer("-", "", " ", "").Replace(strings.TrimSpace(s)))
	b, e := codebook.DecodeString(s)
	if e != nil || len(b) != 16 || codebook.EncodeToString(b) != s {
		return nil
	}
	return b
}
func valid(s string) bool {
	if !utf8.ValidString(s) || strings.TrimSpace(s) != s || s == "" {
		return false
	}
	n := 0
	for _, r := range s {
		switch {
		case r >= 32 && r <= 126:
			n++
		case r >= 0x4e00 && r <= 0x9fff || strings.ContainsRune("，。！？、：；—…《》（）", r):
			n += 2
		default:
			return false
		}
	}
	return n <= 24
}

type packet struct {
	Type          string
	Host          bool
	Pub, To, Text string
	Seq           uint64
	At            int64
}
type peer struct {
	host                      bool
	secret                    []byte
	key                       *ecdh.PrivateKey
	pub, remote, topic, phase string
	invite, session           cipher.AEAD
	sent, seen, await, show   uint64
	last                      time.Time
}

func derive(secret, salt []byte, label string) []byte {
	b, err := hkdf.Key(sha256.New, secret, salt, "SeaWindow/v1/"+label, 32)
	if err != nil {
		panic(err)
	}
	return b
}
func box(key []byte) cipher.AEAD {
	b, err := aes.NewCipher(key)
	if err != nil {
		panic(err)
	}
	a, err := cipher.NewGCMWithRandomNonce(b)
	if err != nil {
		panic(err)
	}
	return a
}
func newPeer(secret []byte, host bool) *peer {
	key, err := ecdh.X25519().GenerateKey(rand.Reader)
	if err != nil {
		panic(err)
	}
	return &peer{host: host, secret: secret, key: key, pub: b64.EncodeToString(key.PublicKey().Bytes()), phase: "wait",
		topic: "sw1-" + b64.EncodeToString(derive(secret, nil, "topic")[:18]), invite: box(derive(secret, nil, "invite"))}
}
func (p *peer) agree(pub string) string {
	if pub == p.pub {
		return ""
	}
	data, e := b64.DecodeString(pub)
	if e != nil {
		return ""
	}
	k, e := ecdh.X25519().NewPublicKey(data)
	if e != nil {
		return ""
	}
	shared, e := p.key.ECDH(k)
	if e != nil {
		return ""
	}
	names := p.pub + pub
	if !p.host {
		names = pub + p.pub
	}
	p.session = box(derive(shared, p.secret, "letter/"+names))
	p.remote = pub
	p.phase = "verify"
	return fmt.Sprintf("%06d", binary.BigEndian.Uint32(derive(shared, p.secret, "match/"+names))%1000000)
}
func (p *peer) seal(m packet) string {
	a := p.session
	if m.Type == "hello" || m.Type == "offer" {
		a = p.invite
	}
	m.Host = p.host
	m.Pub = p.pub
	m.To = p.remote
	m.At = time.Now().Unix()
	raw, _ := json.Marshal(m)
	return b64.EncodeToString(a.Seal(nil, nil, raw, []byte(p.topic)))
}
func (p *peer) unseal(s string) (packet, bool) {
	var m packet
	data, e := b64.DecodeString(s)
	if e != nil || len(data) > 768 {
		return m, false
	}
	a := p.session
	if a == nil {
		a = p.invite
	}
	raw, e := a.Open(nil, nil, data, []byte(p.topic))
	if e != nil || json.Unmarshal(raw, &m) != nil || m.Host == p.host {
		return m, false
	}
	age := time.Now().Unix() - m.At
	if age > 90 || age < -90 {
		return m, false
	}
	if p.session == nil {
		return m, p.phase == "wait" && ((p.host && m.Type == "hello" && m.To == "") || (!p.host && m.Type == "offer" && m.To == p.pub))
	}
	return m, m.To == p.pub && m.Pub == p.remote
}

var client = &http.Client{CheckRedirect: func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }}

func (p *peer) post(ctx context.Context, m packet) bool {
	ctx, cancel := context.WithTimeout(ctx, 8*time.Second)
	defer cancel()
	req, _ := http.NewRequestWithContext(ctx, "POST", service+p.topic, strings.NewReader(p.seal(m)))
	req.Header.Set("X-Cache", "no")
	req.Header.Set("X-Firebase", "no")
	req.Header.Set("Content-Type", "text/plain")
	r, e := client.Do(req)
	if e != nil {
		return false
	}
	defer r.Body.Close()
	io.Copy(io.Discard, io.LimitReader(r.Body, 4096))
	return r.StatusCode == 200
}

type event struct{ Event, Message string }

func listen(ctx context.Context, topic string, out chan<- event) {
	defer close(out)
	req, _ := http.NewRequestWithContext(ctx, "GET", service+topic+"/json", nil)
	req.Header.Set("Accept-Encoding", "identity")
	r, e := client.Do(req)
	if e != nil {
		return
	}
	defer r.Body.Close()
	if r.StatusCode != 200 {
		return
	}
	lines := bufio.NewScanner(r.Body)
	for lines.Scan() {
		var v event
		if json.Unmarshal(lines.Bytes(), &v) != nil {
			continue
		}
		select {
		case out <- v:
		case <-ctx.Done():
			return
		}
	}
}
func run(p *peer, commands <-chan string) string {
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	stream := make(chan event, 16)
	go listen(ctx, p.topic, stream)
	emit("status", "正在连接 ntfy.sh…")
	deadline := time.NewTimer(10 * time.Minute)
	defer deadline.Stop()
	watch := time.NewTimer(15 * time.Second)
	defer watch.Stop()
	var receipt <-chan time.Time
	var confirm <-chan time.Time
	for {
		select {
		case <-watch.C:
			return "连接中断，请重新配对"
		case <-deadline.C:
			return "配对码已过期"
		case <-confirm:
			return "对方未确认连接，请重新配对"
		case <-receipt:
			p.await = 0
			receipt = nil
			emit("status", "未收到回执，请向对方确认")
		case v, ok := <-stream:
			if !ok {
				return "未连上 ntfy.sh 或连接中断，请重试"
			}
			watch.Reset(100 * time.Second)
			if v.Event == "open" {
				if p.host {
					code := codebook.EncodeToString(p.secret)
					emit("code", code[:5]+"-"+code[5:10]+"-"+code[10:15]+"-"+code[15:20]+"-"+code[20:])
				} else {
					if !p.post(ctx, packet{Type: "hello"}) {
						return "无法提交配对请求"
					}
					emit("status", "等待回应，请确认配对码有效")
					confirm = time.After(35 * time.Second)
				}
				continue
			}
			if v.Event != "message" {
				continue
			}
			m, ok := p.unseal(v.Message)
			if !ok {
				continue
			}
			if p.phase == "wait" {
				pin := p.agree(m.Pub)
				if pin == "" {
					continue
				}
				confirm = nil
				if p.host {
					if !p.post(ctx, packet{Type: "offer"}) {
						return "无法发出核对码"
					}
					emit("verify", pin)
				} else {
					emit("compare", pin)
				}
				continue
			}
			switch m.Type {
			case "accept":
				if !p.host && p.phase == "verify" {
					if !p.post(ctx, packet{Type: "ready"}) {
						return "确认失败"
					}
					deadline.Stop()
					p.phase = "ready"
					emit("ready", "已配对，可以互发短句")
				}
			case "ready":
				if p.host && p.phase == "accepted" {
					confirm = nil
					deadline.Stop()
					p.phase = "ready"
					emit("ready", "已配对，可以互发短句")
				}
			case "bye":
				return "对方已断开"
			case "text":
				if p.phase != "ready" || m.Seq <= p.seen || !valid(m.Text) {
					continue
				}
				p.seen = m.Seq
				if p.show != 0 || time.Since(p.last) < 10*time.Second {
					p.post(ctx, packet{Type: "busy", Seq: m.Seq})
					continue
				}
				p.show = m.Seq
				emit("letter", m.Text)
			case "shown", "busy":
				if p.await == 0 || p.await != m.Seq {
					continue
				}
				receipt = nil
				p.await = 0
				if m.Type == "shown" {
					emit("status", "已送达，对方正在播放")
				} else {
					emit("status", "对方暂时无法播放，请稍后再发")
				}
			}
		case line, ok := <-commands:
			op, arg, _ := strings.Cut(line, "\t")
			if !ok || op == "stop" {
				if p.session != nil {
					bye, stop := context.WithTimeout(ctx, 2*time.Second)
					p.post(bye, packet{Type: "bye"})
					stop()
				}
				return "已断开"
			}
			switch op {
			case "approve":
				if !p.host || p.phase != "verify" {
					continue
				}
				p.phase = "accepted"
				emit("status", "正在确认连接…")
				if !p.post(ctx, packet{Type: "accept"}) {
					return "配对失败"
				}
				confirm = time.After(15 * time.Second)
			case "send":
				if p.phase != "ready" || !valid(arg) {
					emit("status", "请先配对，最多 12 个汉字或 24 个英文字符")
					continue
				}
				if p.await != 0 {
					emit("status", "上一封还在途中")
					continue
				}
				p.sent++
				p.await = p.sent
				if !p.post(ctx, packet{Type: "text", Text: arg, Seq: p.sent}) {
					p.await = 0
					emit("status", "发送失败，请检查网络")
					continue
				}
				receipt = time.After(15 * time.Second)
				emit("status", "等待对方播放…")
			case "shown", "busy":
				if p.show != 0 {
					if op == "shown" {
						p.last = time.Now()
					}
					if !p.post(ctx, packet{Type: op, Seq: p.show}) {
						emit("status", "回执发送失败")
					}
					p.show = 0
				}
			}
		}
	}
}
func main() {
	lines := make(chan string, 16)
	go func() {
		defer close(lines)
		scanner := bufio.NewScanner(os.Stdin)
		for scanner.Scan() {
			lines <- scanner.Text()
		}
	}()
	for line := range lines {
		op, arg, _ := strings.Cut(line, "\t")
		if op != "new" && op != "join" {
			continue
		}
		if op == "new" {
			arg = randomCode()
		}
		secret := parseCode(arg)
		if secret == nil {
			emit("end", "配对码格式不对，请重新粘贴")
			continue
		}
		emit("end", run(newPeer(secret, op == "new"), lines))
	}
}
