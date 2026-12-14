<script>
  let visible = $state(true);
</script>

<button id="toggle" onclick={() => visible = !visible}>Toggle</button>
{#if visible}
  <section><p id="message">Conditional widget</p></section>
{/if}
