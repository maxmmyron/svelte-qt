<script>
  let count = $state(0);
  let input = $state('');
  let pressed = $state('');
  let released = $state('');
  let checked = $state(true);
  let choice = $state('b');
  let submitted = $state(false);

  function handleKeyDown(event) {
    if (event.key === 'Backspace') event.preventDefault();
    if (event.key === 'Enter') pressed = `${event.key}:${event.ctrlKey}:${event.target.value}`;
  }
</script>

<button id="increment" onclick={() => count++}>Increment</button>
<output id="click-result">Count: {count}</output>

<input
  id="field"
  value={input}
  oninput={(event) => input = event.target.value}
  onkeydown={handleKeyDown}
  onkeyup={(event) => { if (event.key === 'Enter') released = event.key; }}
/>
<output id="input-result">Hello {input}!</output>
<output id="keydown-result">{pressed}</output>
<output id="keyup-result">{released}</output>

<input id="check" type="checkbox" checked onchange={(event) => checked = event.target.checked} />
<output id="checkbox-result">{checked ? 'Checked' : 'Unchecked'}</output>

<select id="choice" value={choice} onchange={(event) => choice = event.target.value}>
  <option value="a">Alpha</option>
  <option value="b">Beta</option>
</select>
<output id="select-result">Choice: {choice}</output>

<form onsubmit={(event) => { event.preventDefault(); submitted = true; }}>
  <button id="submit" type="submit">Submit</button>
</form>
<output id="submit-result">{submitted ? 'Submitted' : 'Not submitted'}</output>
