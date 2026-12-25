package main

import (
	"strings"
	"testing"
)

func TestPair(t *testing.T) {
	c := randomCode()
	grouped := strings.ToLower(c[:5] + "-" + c[5:])
	host := newPeer(parseCode(c), true)
	guest := newPeer(parseCode(grouped), false)
	bystander := newPeer(parseCode(randomCode()), true)
	if host.topic != guest.topic || bystander.topic == host.topic || strings.Contains(host.topic, c) {
		t.Fatal("channel")
	}
	hello := guest.seal(packet{Type: "hello"})
	if _, ok := bystander.unseal(hello); ok {
		t.Fatal("wrong invitation")
	}
	if _, ok := guest.unseal(hello); ok {
		t.Fatal("echo")
	}
	request, ok := host.unseal(hello)
	if !ok {
		t.Fatal("invitation")
	}
	pin := host.agree(request.Pub)
	offer, ok := guest.unseal(host.seal(packet{Type: "offer"}))
	if !ok {
		t.Fatal("reply")
	}
	if len(pin) != 6 || pin != guest.agree(offer.Pub) {
		t.Fatal("confirmation")
	}
	letter := guest.seal(packet{Type: "text", Text: "生日快乐", Seq: 1})
	if strings.Contains(letter, "生日快乐") {
		t.Fatal("plaintext")
	}
	got, ok := host.unseal(letter)
	if !ok || got.Text != "生日快乐" || got.Seq != 1 {
		t.Fatal("letter")
	}
	replay := newPeer(parseCode(c), true)
	if _, ok := replay.unseal(letter); ok {
		t.Fatal("other session")
	}
	if _, ok := host.unseal(hello); ok {
		t.Fatal("stale handshake")
	}
}
func TestFields(t *testing.T) {
	for s, ok := range map[string]bool{"你好": true, "Go 你好": true, "12345678": true, "明天见！": true, "1234567890123456789012345": false, "你好啊小鱼": true, "一二三四五六七八九十甲乙丙": false, "\nstop": false, "A\tB": false, "": false, "😀": false, "a\x00": false} {
		if valid(s) != ok {
			t.Errorf("unexpected validation %q", s)
		}
	}
	if parseCode("not-a-code") != nil || parseCode("") != nil {
		t.Fatal("accepted malformed invitation")
	}
}
