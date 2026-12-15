(() => {
  const canvas = document.querySelector('.hero-tablet');
  const motion = matchMedia('(min-width: 701px) and (prefers-reduced-motion: no-preference)');
  if (!canvas) return;
  const still = () => canvas.classList.add('static');
  if (!motion.matches) return still();
  const ctx = canvas.getContext('2d');
  if (!ctx) return still();

  // Same three cubic curves and pressure profile as the setup film.
  const knots = [[-92,47],[-74,-45],[75,-82],[5,-34],[-88,27],[-60,94],[28,19],[104,-41],[37,62],[85,22]];
  function point(t) {
    const i = Math.min(2, Math.floor(t*3));
    const v = t*3-i, u = 1-v;
    const weights = [u**3, 3*u*u*v, 3*u*v*v, v**3];
    return [0,1].map(axis => weights.reduce((sum,w,j) => sum+w*knots[i*3+j][axis],0));
  }
  const points = Array.from({length:241}, (_,i) => point(i/240));
  function ease(t) {
    t = Math.min(1,Math.max(0,t));
    return t*t*(3-2*t);
  }
  const board = new Image(), pen = new Image();
  board.src = 'media/board.webp';
  pen.src = 'media/stylus.webp';
  let start;
  function draw(now) {
    if (!motion.matches) {
      still();
      ctx.clearRect(0,0,960,880);
      return;
    }
    start ??= now;
    const ms = now-start;
    const t = ease((ms-160)/1520), rise = ease((ms-1680)/320);
    ctx.clearRect(0,0,960,880);
    ctx.drawImage(board,0,0);
    ctx.save();
    ctx.scale(2,2);
    ctx.translate(227,278);
    ctx.rotate(-.29);
    ctx.transform(1,0,.18,.84,22,0);
    ctx.lineCap = 'round';
    ctx.strokeStyle = '#d6ff58';
    for(let i=1;i<=240*t;i++){
      const f = i/240;
      ctx.lineWidth = 1.06*(1+8*Math.abs(Math.sin(f*8.9+.15))**1.7)*(1-f*.88)**.4;
      ctx.beginPath();
      ctx.moveTo(...points[i-1]);
      ctx.lineTo(...points[i]);
      ctx.stroke();
    }
    const tip = ctx.getTransform().transformPoint(new DOMPoint(...point(t)));
    ctx.restore();
    ctx.save();
    ctx.translate(tip.x,tip.y-2*(18*(1-ease(ms/160))+23*rise));
    ctx.rotate(.51+.10*Math.sin(t*Math.PI)-.14*rise);
    ctx.drawImage(pen,-48,-480,96,512);
    ctx.restore();
    if(ms<2000) requestAnimationFrame(draw);
  }
  Promise.all([board.decode(),pen.decode()]).then(()=>requestAnimationFrame(draw)).catch(still);
})();
