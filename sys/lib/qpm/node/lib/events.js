// node:events -- EventEmitter.  Pure JS.

export function EventEmitter() {
  EventEmitter.init.call(this);
}
EventEmitter.defaultMaxListeners = 10;
EventEmitter.init = function () {
  if (!this._events || this._events === Object.getPrototypeOf(this)._events) {
    this._events = Object.create(null);
  }
  this._maxListeners = this._maxListeners || undefined;
};

function add(target, type, listener, prepend) {
  if (typeof listener !== "function") {
    throw new TypeError('The "listener" argument must be of type function');
  }
  if (!target._events) target._events = Object.create(null);
  if (target._events.newListener !== undefined) {
    target.emit("newListener", type, listener.listener ? listener.listener : listener);
  }
  const list = target._events[type] || (target._events[type] = []);
  if (prepend) list.unshift(listener); else list.push(listener);
  return target;
}

const proto = EventEmitter.prototype;
proto._events = undefined;
proto._maxListeners = undefined;
proto.setMaxListeners = function (n) { this._maxListeners = n; return this; };
proto.getMaxListeners = function () {
  return this._maxListeners === undefined ? EventEmitter.defaultMaxListeners : this._maxListeners;
};
proto.on = proto.addListener = function (type, fn) { return add(this, type, fn, false); };
proto.prependListener = function (type, fn) { return add(this, type, fn, true); };
function onceWrapper(target, type, fn) {
  const w = function (...args) {
    target.removeListener(type, w);
    return fn.apply(target, args);
  };
  w.listener = fn;
  return w;
}
proto.once = function (type, fn) { return this.on(type, onceWrapper(this, type, fn)); };
proto.prependOnceListener = function (type, fn) { return this.prependListener(type, onceWrapper(this, type, fn)); };
proto.off = proto.removeListener = function (type, fn) {
  const list = this._events && this._events[type];
  if (!list) return this;
  for (let i = list.length - 1; i >= 0; i--) {
    if (list[i] === fn || list[i].listener === fn) {
      list.splice(i, 1);
      if (list.length === 0) delete this._events[type];
      if (this._events.removeListener !== undefined) this.emit("removeListener", type, fn);
      break;
    }
  }
  return this;
};
proto.removeAllListeners = function (type) {
  if (!this._events) return this;
  if (type === undefined) this._events = Object.create(null);
  else delete this._events[type];
  return this;
};
proto.emit = function (type, ...args) {
  const list = this._events && this._events[type];
  if (!list || list.length === 0) {
    if (type === "error") {
      const er = args[0];
      if (er instanceof Error) throw er;
      const e = new Error("Unhandled error. (" + String(er) + ")");
      e.context = er;
      throw e;
    }
    return false;
  }
  for (const fn of list.slice()) fn.apply(this, args);
  return true;
};
proto.listeners = function (type) {
  const list = this._events && this._events[type];
  return list ? list.map((f) => f.listener || f) : [];
};
proto.rawListeners = function (type) {
  const list = this._events && this._events[type];
  return list ? list.slice() : [];
};
proto.listenerCount = function (type) {
  const list = this._events && this._events[type];
  return list ? list.length : 0;
};
proto.eventNames = function () { return this._events ? Reflect.ownKeys(this._events) : []; };

EventEmitter.EventEmitter = EventEmitter;
EventEmitter.once = function (emitter, name) {
  return new Promise((resolve, reject) => {
    const onError = (err) => { emitter.removeListener(name, onEvent); reject(err); };
    const onEvent = (...args) => { emitter.removeListener("error", onError); resolve(args); };
    emitter.once(name, onEvent);
    if (name !== "error") emitter.once("error", onError);
  });
};
EventEmitter.listenerCount = (emitter, type) => emitter.listenerCount(type);

export default EventEmitter;
