var foo = {
    dataX: 0,
    get x() { return this.dataX; },
    set x(a) { this.dataX = a; }
};

foo.x++;
console.log(foo.x === 1);
