<script>
  let score = $state(25);
</script>

<input id="slider" type="range" min="0" max="100" value={score} oninput={(event) => score = Number(event.target.value)} />
<progress id="progress" value={score} max={100}></progress>
