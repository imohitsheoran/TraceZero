public class Sample5 {
    private final int value = 5;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample5().add(1));
    }
}
