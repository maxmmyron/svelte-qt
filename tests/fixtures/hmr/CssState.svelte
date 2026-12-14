<script>
  let count = $state(0);
</script>

<label id="count" text="Count: {count}" />
<button id="increment" onclick={() => count++}>Increment</button>
