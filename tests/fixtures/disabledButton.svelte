<script>
  let disabled = $state(false);
</script>

<button id="toggle" onclick={() => disabled = !disabled}>Toggle disabled</button>
<button id="target" {disabled}>Target</button>
